# The Android port: first look and plan (phases 1 and 2 passed, 3 and 4 all but the pad and the sound)

Written 2026-12-10 (first look) and 2026-12-11 (the plan). Nothing here has
been built or tried yet: the facts about our code were checked in the source,
the rest is an estimate until phase 1 below has run. This work lives only on
the local branch `android` until the maintainer says otherwise.

**Summary**: a medium-sized job, not a rewrite. Most of the program carries
over. The deciding question is whether our recompiler is exact and fast
enough on ARM64; phase 1 answers it cheaply, before any Android app exists.

**The test device**: one phone, a **Google Pixel 3** running **CalyxOS**
(found to be Android 14, API 34, at phase 0; no Google services). Everything is tested there: the
handhelds the port aims at later are faster ARM64 machines of the same kind,
so what works on the Pixel 3 works on them. The app is installed with
`adb install` (no store); it needs no Google services.

## What carries over

- **SDL3** (window, input, audio) supports Android: it ships an Android
  Gradle project with a small Java activity (`SDLActivity`) that loads the
  program as a native library (`libmain.so`). Pads show up as ordinary
  gamepads.
- **Vulkan**: our renderer asks for very little (only `VK_KHR_swapchain`, no
  optional device features, no compressed texture formats), so the Pixel 3's
  Adreno 630 (Vulkan 1.1) is enough. The shaders are SPIR-V made at build time
  by the host's `glslc`, which cross-builds unchanged.
- **No x86-only code**: no SSE intrinsics or inline assembly in `src/`;
  Musashi (68000), the Z80 core and the MPEG audio decoder are portable C/C++.
- **The recompiler**: MIR has an ARM64 code generator, and it flushes the
  instruction cache after writing code (`__builtin___clear_cache` in its
  code publishing). The build already uses `-ffp-contract=off`, so ARM's
  fused multiply-add cannot make the interpreter and the translated code
  differ (TECHNICAL.md 8).
- **The cache** `cache/<set>/blocks.bin` holds the game's block addresses
  and words, not machine code: the same file works on any CPU.
- **Cross-building**: CMake already builds Musashi's table maker with the
  host's compiler when cross-compiling (as for Windows).
- **`cab603_headless` does not link SDL**: it can run on the phone from
  `adb shell` with no app at all.
- **The widescreen work**: the Pixel 3's screen is 2160x1080 (2:1), inside
  our 4:3-32:9 range, so the wide picture and the spread HUD apply as they are.

## What needs work (found in the code)

1. **Paths**: the program uses paths relative to where it runs: `roms`,
   `save`, `cache`, `data/<set>` (`src/main.cpp`, `core/src/core/ui/frontend.h`,
   `core/src/core/board/model3.cpp`, `core/src/core/tools/headless.cpp`). The least change: at
   start on Android, `chdir` to the app's own external files folder
   (`SDL_GetAndroidExternalStoragePath()`, i.e.
   `Android/data/<app id>/files`), so every relative path keeps working. That
   folder can be reached from a PC over USB and by `adb`, which helps testing.
2. **Bringing in the zips**: Android 11 and later do not let apps browse
   shared folders. The player picks their zips with the system file picker
   (`SDL_ShowOpenFileDialog`, which returns `content://` addresses that
   `SDL_IOFromFile` can open on Android); we copy them into `roms/` and run
   our import (`core/src/core/board/romset_import.*`) as now. For testing, `adb push`
   into the folder above is enough.
3. **Executable memory**: `core/src/core/recomp/jit.cpp` maps code memory and makes it
   writable and executable at once while MIR writes (`mmap` / `mprotect`
   with `PROT_WRITE | PROT_EXEC`). Android allows this to apps (other
   emulators' recompilers do it), but `adb shell` and an app run under
   different security rules: check it in both (phases 1 and 3). If an app is
   refused, the fallback is a W^X switch (write, then make read+execute) in
   `code_protect`, which MIR already calls on both sides.
4. **Bionic (Android's C library) differences**: `core/src/core/platform/threads.cpp`
   uses `mallinfo2()` (glibc only; Bionic has `mallinfo()`) and reads
   `/proc/loadavg`, `/proc/meminfo`, `/proc/self/*` for the F10 dump and
   `--mem-every`: these must build, and fail quietly where refused.
5. **SDL for Android**: the CMake file finds the system's SDL3 or fetches
   it (`D2_FETCH_SDL`); for Android it is built from source with the NDK,
   and its Java files go into the app (zlib licence: THIRD_PARTY.md).
6. **The app's life**: pause the board and the sound when Android sends the
   app to the background (`SDL_EVENT_WILL_ENTER_BACKGROUND` /
   `DID_ENTER_FOREGROUND`); the Vulkan surface is destroyed while in the
   background and must be made again with the swapchain. Android's Back
   button arrives as a key: it must act as the menus' back, not quit.
7. **Pad-only menus**: menus and Settings were made with a keyboard and mouse
   at hand in places; everything must be reachable with a pad alone (a
   USB-C or Bluetooth pad on the phone; touch controls are not planned).
8. **First launch**: the PREPARE screen's jobs (logos, the dome pack, Scud's
   packs, the light bake) and the recompiler's ahead-compiling of ~40,000
   cached blocks run on the phone's cores: measure them; they may be slow
   and hot.

## Speed: the deciding question

TECHNICAL.md 8 measured a race at ~383% of real time with the recompiler on
the development laptop, the interpreter alone at ~34%. The Pixel 3's
Snapdragon 845 has 4 fast cores (Cortex-A75 class, 2.8 GHz), very roughly a
third of a laptop core each: **around real time, borderline**, if the
recompiler works; the interpreter alone is far too slow. Phones slow down
when hot, so speed is watched over a whole race, not a few seconds. It has
8 cores in all, 4 of them slow ones: thread counts that come from
`hardware_concurrency()` (the recompiler, the light bake, the packs) may need
to count only the fast cores. 4 GB of memory: a race with the GPU was ~1 GB
on the laptop (TECHNICAL.md 8), so it should fit.

**Measured (phase 1)**: a BEGINNER race on the Pixel 3 at ~124% of real
time without sound and ~95% with it; the laptop ~268% without sound. As
estimated: borderline. Moving the sound off the game thread would very
likely put the Pixel 3 over real time. **Done in phase 5** (every platform,
TECHNICAL 6 "The sound on its own thread"): a headless race on the Pixel 3
went from ~94% to ~120% of real time.

Being borderline on the Pixel 3 is acceptable: correct and close to full
speed there means comfortable on a current handheld (Snapdragon 8 Gen 2 /
G3x class). Being correct is the part that must pass.

## The plan

Each phase is about one session's work and ends in a check that is passed or
failed on the phone. Do them in order: phase 1 decides whether the rest is
worth doing.

### Phase 0: tools and the phone

**Status (2026-12-11): done.** Rebased onto `main`; NDK r30 and platform 32
installed, JDK 17 installed, the NDK's ARM64 compiler checked; the phone
answers API **34** (CalyxOS on Android 14, not 12 as first thought) (TECHNICAL 17).

- Rebase `android` onto the current `main` (local only).
- On the development machine: the Android SDK command-line tools, the
  platform tools (`adb`), the NDK (a current r27-or-later), a JDK 17, and
  `glslc` (already used). Write the setup into TECHNICAL.md (a new section)
  as steps, no machine-specific paths.
- On the phone: developer options and USB debugging on; `adb devices` sees
  it. A pad that works with it (USB-C or Bluetooth) for later phases.
- **Done when**: `adb shell getprop ro.build.version.sdk` answers (31 or 32
  is expected for Android 12).

### Phase 1: the board on ARM64, no app

**Status (2026-12-11): passed.** Checks 1-3 exact, speed measured
(TECHNICAL 17 "Phase 1"): a race at ~124% of real time without sound,
**~95% with the sound** (it shares the game thread); the ahead compile of a
warm block cache takes ~35 s. Built at API 33, not 31: see phase 2's
first point. Bionic needed no fix (`mallinfo2` was already glibc-only).

- `core/tools/build_android.sh`: configures CMake with the NDK's toolchain file
  (`arm64-v8a`, a minimum API level of 31 for now), building only
  `cab603_headless` into `build-android/`, like `core/tools/build_windows.sh`
  builds into `build-win/`. SDL is not needed for this target: make the SDL
  lookup skippable for headless-only builds.
- Fix what Bionic refuses to build (`mallinfo2`, anything else found).
- Push the binary and this machine's `data/dayto2pe/` (made by our import:
  never leaves the two machines) to `/data/local/tmp/cab603/` with `adb`,
  and run there from `adb shell`.
- Checks, in order (the check-exact skill's runs, with the phone's results
  pulled back and compared on the PC):
  1. The **interpreter** (`M3_NO_JIT=1`): its PC file and RAM dump
     (`M3_PC_FILE`, `--dump-ram`) after 3000 frames equal the laptop's
     byte for byte (our runs repeat exactly, so any difference is an ARM
     difference in our C++: float rounding, signed shifts, char signedness).
  2. The **recompiler, block by block**: `M3_JIT_CHECK=1 M3_NO_JIT_CACHE=1`.
  3. The **recompiler, whole runs**: PC file and RAM dump equal to the
     interpreter's (as `core/tools/dev/jit_exact.sh` does on the PC; a version of
     it that runs over `adb`).
  4. **Speed**: a race with the recompiler (`--no-sound`, the usual BEGINNER
     presses), % of real time printed, over 3600+ frames, then again with
     the phone warm. Also the time to ahead-compile the block cache.
- **Done when**: 1-3 exact, 4 measured. **Stop and rethink** if the
  recompiler is not exact (the cause may be in MIR's ARM64 code generator:
  that is research, not porting) or far below real time (look for where the
  time goes before building an app).
- Log everything in TECHNICAL.md (its own `###` headings).

### Phase 2: the picture on the phone, still no app (passed 2026-12-11)

- **The Vulkan 1.1 path** (the maintainer's choice, 2026-12-11): the Pixel 3's
  Adreno 630 has Vulkan 1.1 only, without dynamic rendering. The renderer
  now draws with render passes and framebuffers on such GPUs
  (`core/src/core/video/vk_passes.cpp`), made from the same descriptions the 1.3 path
  uses; the drawing code is shared. It also serves Adreno 650-class
  handhelds. On the PC `M3_VK11=1` forces it: pictures **identical** to the
  1.3 path's. Details: TECHNICAL 17 "Phase 2".
- The minimum Android API is back to **31** (the 1.3 calls are looked up at
  run time, not linked).
- `cab603_headless --gpu` on the phone: a race's pictures match the
  laptop's apart from GPU rounding (thin lines on the HUD's texel edges).
- **The GPU's frame time** on the Pixel 3 (TECHNICAL 17 "Phase 2: the
  Pixel 3's frame time"): GPU-bound (the CPU's part ~3 ms); full settings
  ~130 ms at 2160x1080; plain (no MSAA, no bloom) ~21-35 ms at 960x540 to
  1280x720. **The Pixel 3 cannot reach 60 pictures a second** at any size
  with this renderer; ~30 at 720p plain. The game runs on its own thread,
  so the picture rate drops, not the game's speed. Current handhelds
  (Adreno 740-class) are several times faster.
- For phase 3: a render scale (draw at 540p-720p, scale up to the screen)
  and phone defaults (MSAA off, bloom off, the arcade's texture filter);
  tiler savings for later (MSAA targets in lazily allocated memory, pass A
  and B in one render pass).

### Phase 3: the app

**Status (2026-12-11): built and run on the Pixel 3; the pad and the sound
wait on the maintainer.** `core/tools/build_android.sh --app` makes a 6 MB APK
(`build-android-app/cab603.apk`, no game data: the sharing check opens it).
On the phone the app imports `dayto2pe.zip` pushed into `files/roms/`, makes
the logo, shows the title menu in landscape, full screen, the screen kept on;
a scripted BEGINNER race (the launch's `--es args`) plays with pictures right
at 1440x720 (the render scale), the recompiler running from the app (88% of
arcade speed with its cache made, 83% the first time); leaving the app and
coming back gets the picture back. Not checked here (no pad on the phone,
sound not heard): a race with a pad, with sound. Details: TECHNICAL 17
"Phase 3".

- `android/`: our own small Gradle project (Android Gradle plugin, the SDL
  Java activity from SDL's source, a manifest, an icon of our own) that
  builds `libmain.so` from the same CMake file (`cab603` as a shared library
  on Android) and makes an APK. A neutral app id with no personal names.
  The APK holds **no game data** (docs/SHARING.md; the sharing check
  extended to look inside APKs).
- Start-up on Android: `chdir` to the app's external files folder (above),
  with `roms/`, `save/`, `cache/`, `data/` inside it.
- Executable memory checked again inside the app (point 3 above).
- Sound through SDL (AAudio underneath): check its latency and that the
  sound thread keeps up.
- Landscape only, full screen, the screen kept on while playing.
- **Done when**: with zips pushed by `adb`, the app imports them, shows the
  menu, and a BEGINNER race plays with a pad, with sound, on the phone.

### Phase 4: the zips and the menus

**Status (2026-12-11): done but for a real pad on the phone.** From a
cleared app with the zip in the phone's Download folder, driven by key
events alone: "Choose zips…", Android's picker, the copy into the app, the
import, PREPARE, the menus, Play, coin and start to the course select. The
picker's copies are removed once made; Fullscreen hidden and the texts made
for a phone; the state dump on both sticks pressed in, held 1 s. Waits on
the maintainer: the same with a real pad (with phase 3's sound check).
Details: TECHNICAL 17 "Phase 4".

- An "Import zips" entry in the menus on Android: the system file picker,
  copy into `roms/`, our import, the PREPARE screen as on the PC.
- Every menu and Settings page reachable with the pad alone; the Back button
  as back; settings that make no sense on a phone (window size, ...) hidden
  there.
- The F10 state dump on a pad combination (dumps land in `save/dumps/`,
  pulled with `adb`).
- **Done when**: a fresh install, with only the phone and a pad, gets from
  the zips to a race.

### Phase 5: the app's life and long play

- Background and back (home button, screen off, a call): the board and the
  sound pause and continue; the Vulkan surface and swapchain made again.
- Heat and speed over 20+ minutes of races; thread counts on the fast cores;
  frame pacing (the game's ~57.5 Hz against the phone's 60 Hz screen).
- Both games (Daytona USA 2 PE, Scud Race Plus), the dome, linked play over
  Wi-Fi between the phone and a PC (the UDP beacon may need Android's
  multicast lock).
- **Done when**: an hour of mixed play with no crash, and the speed known.
- **Status (2026-12-11)**: the app away (board held, EEPROM saved, the pause
  menu on return), the sound on its own thread, Wi-Fi link play (heard,
  joined; the ROM's firewall had to allow the app), Scud and the dome, 22
  minutes of races with no crash: done (TECHNICAL 17 "Phase 5"). Phase 5b: the
  3D scene built on a thread of its own: the board now keeps the arcade's
  pace in a PE race on the Pixel 3 (55.6-57.5 frames a second, against
  37-44 with the scene on the game thread; TECHNICAL 17 "Phase 5b"). Left:
  the pictures (~20 a second in a race: the renderer ~40 ms a picture); a
  two-car race and an hour of mixed play with a real pad.

### Phase 6: packaging (later, when the maintainer decides)

- A signed release APK (the signing key kept off the repository), built by a
  script like the other packages, and in time CI. README and PROGRESS.md on
  `main` only when the maintainer decides the port is ready to show.

## Rules that still hold

- Clean room: our own code; other people's Android ports of Model 3 games
  (or their recompilers) are not looked at, run or copied.
- Nothing of any game in the repository or the APK: the player's zips are
  imported on the phone, as on the PC.
- Nothing identifying in this branch: no names, e-mails, home paths or
  device serial numbers in code, scripts, docs or commit messages.
- The branch stays local: not pushed until the maintainer asks.

## Rough size

Phase 0-1: two sessions (done; MIR's ARM64 code generator needed nothing). Phase 2: one session (done). Phases 3-4: a few sessions to something playable. Phases 5-6:
polish, as long as wanted.
