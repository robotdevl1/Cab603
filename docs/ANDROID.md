# An Android port: first look (not started)

Notes from a first look on 2026-12-10, before any planning or building.
This is an estimate from reading the code and the build, not from a
build: nothing here has been tried yet. The target is an Android handheld
(a portable game system with built-in controls), not a touch-screen phone.

**Summary**: a medium-sized job, not a rewrite. Most of the program carries
over. The open question is whether our recompiler works correctly and fast
enough on ARM64, and that can be checked cheaply before any Android work.

## What carries over

- **SDL3** (window, input, audio) supports Android: it ships an Android
  Studio / Gradle project with a small Java activity (`SDLActivity`) that
  loads the program as a native library. A handheld's built-in controls
  show up as an ordinary gamepad.
- **Vulkan**: our renderer asks for very little (only
  `VK_KHR_swapchain`, no optional device features, no compressed texture
  formats), so any recent Adreno GPU's Vulkan 1.1 is enough. The shaders
  are already SPIR-V, made at build time (`glslc`).
- **No x86-only code**: no SSE intrinsics or inline assembly in `src/`;
  Musashi (68000), the Z80 core and the MPEG audio decoder are portable C/C++.
- **The recompiler**: MIR supports ARM64 (PROGRESS.md), and the build
  already uses `-ffp-contract=off` so ARM's fused multiply-add cannot make
  the interpreter and the translated code differ (TECHNICAL.md 8).
- **CMake** builds with the Android NDK's toolchain file: the program
  becomes a `.so` inside the app.

## What needs work

1. **Storage and the ROMs**. The program reads and writes paths relative
   to where it runs: `roms`, `save`, `cache`, `data/<set>`
   (`src/main.cpp`, `src/ui/frontend.h`, `src/tools/headless.cpp`). On
   Android these must move to the app's own storage (`SDL_GetPrefPath` or
   the app's internal and external files folders). The player's zips must
   come in through Android's file picker (Storage Access Framework: Android
   11 and later do not let apps browse shared folders freely), then go
   through our import (`src/board/romset_import.*`) as now. This is the
   main Android-only piece of work.
2. **The recompiler on ARM64 is untested**. It has run only on x86-64
   (Linux, and Windows through MinGW). TECHNICAL.md 8's notes on MIR's
   internals (the kept code allocator, the `.lcN` data items read in
   place) describe its x86-64 code generator; ARM64's may differ.
   `M3_JIT_CHECK=1` (every block's first runs compared with the
   interpreter) is the tool for finding out. If MIR has ARM64 bugs, this
   is the slowest part.
3. **Executable memory**: the recompiler's allocator maps memory and
   makes it executable (`mmap` / `mprotect`). Android allows this for
   anonymous memory (other emulators' JITs do it); check it on a recent
   Android version.
4. **Small things**:
   - `src/platform/threads.cpp` reads `/proc` files for diagnostics
     (`/proc/loadavg` and others may be refused on Android): they must
     fail quietly.
   - Menus and Settings were made with keyboard and mouse at hand in
     places; check everything can be reached with the pad alone.
   - The first launch's work (scenery packs, light baking) may be slow and
     hot on a handheld; a way to bring those over from a PC run may be
     better.
   - The app's lifecycle: pausing when Android sends it to the
     background, and the Vulkan surface being lost and made again.

## Speed: the deciding question

TECHNICAL.md 8 measured a race at ~383% of real time with the recompiler
on the maintainer's laptop, and the interpreter alone at ~34%. So:

- **The recompiler must work on ARM64**: without it nothing is playable.
- A Snapdragon 8 Gen 2 / 8 Gen 3 / G3x Gen 2 class handheld (AYN Odin 2,
  AYN Thor, Retroid Pocket 5 and similar): a fast core is very roughly
  half to two-thirds of a recent laptop core, so full speed with room to
  spare, if the recompiler works.
- The GPU side (bloom, the wide picture) should be fine at a handheld's
  own screen resolution.

## Test devices at hand

- **Anbernic RG35XX H**: not usable. Allwinner H700 (4x Cortex-A53 at
  1.5 GHz, roughly 1/5 to 1/8 of a laptop core: ~50-75% of real time at
  best), 1 GB RAM, Mali-G31 (Vulkan on Linux experimental at best), and it
  runs Linux-based firmware, not Android.
- **Google Pixel 3**: worth trying. Snapdragon 845 (Cortex-A75-based
  cores at 2.8 GHz, very roughly 1/3 of a laptop core: around real
  time, borderline), Adreno 630 with real Vulkan 1.1, 4 GB RAM, Android
  12. Phones slow down when hot, so watch speed over a whole race. Needs a
  USB-C or Bluetooth pad (no touch controls planned). Its cores are
  ARM64 like the handhelds', so it settles the recompiler's correctness
  either way: correct and near full speed on an 845 means comfortable on a
  current handheld.

## The likely first steps (to be made into a proper plan)

1. Build the headless tool (`src/tools/headless.cpp`) for ARM64 with the
   NDK and run it on the Pixel 3 (adb shell or Termux) with
   `M3_JIT_CHECK=1`, then without it for speed. No Android app, no
   window: tests the CPU side and the recompiler on ARM64 alone.
   (An ARM64 Linux machine or a cloud ARM64 instance would do the same.)
2. If that passes: wrap the program in SDL's Android project, move
   storage to the app's folders, add the ROM import through the file
   picker, then run it on the device.
3. Then: the pad-only menus, the app's lifecycle, first-launch work,
   packaging (an APK; nothing of any game inside, as `docs/SHARING.md`).

Rough size, if step 1 passes: a few days of focused work to something
playable, then polish.
