# 1a. Build: Linux, Windows, Android

## What you will learn

- How to build Cab603 from source on Linux, and cross-compile it for
  Windows and Android from the same Linux machine.
- What the build fetches, what it makes, and why the game's code is never
  part of it.
- How to check that a build works without owning the game (the tests),
  and with it (a scripted race in the headless tool).

This is the first chapter: it needs nothing from the others. Chapter
[1b](1b-import-and-play.md) takes over once the program is built.

## What a build holds, and what it never holds

Cab603 runs a 1998 arcade game, but **the program holds no part of it**.
The build makes programs from our own source and from open-source
libraries. The player's ROM zips are read only when the program runs, on
the player's machine:

```mermaid
flowchart LR
  src["our source<br/>(src/, tools/)"] --> cmake[CMake + Ninja]
  core["the core, core603<br/>(the submodule core/)"] --> cmake
  libs["fetched libraries<br/>SDL3, MIR, Musashi,<br/>a Z80 core, stb"] --> cmake
  cmake --> win["build/cab603<br/>(the window)"]
  cmake --> hl["build/cab603_headless<br/>(no window: tests, tools)"]
  cmake --> tests["build/core603_tests<br/>build/cab603_tests<br/>(no game needed)"]
  zips["the player's zips"] -. "at run time,<br/>on their machine" .-> data["data/&lt;set&gt;/<br/>cache/&lt;set&gt;/"]
  win --> data
```

The `data/` and `cache/` folders (the unpacked ROMs, the recompiler's
translated code, the scenery packs) are made from the player's ROMs, so
they are never committed and never shipped. Chapter 13a explains the
sharing rules; for now it is enough that `./build.sh` makes only programs.

The game's code is not translated at build time either. The recompiler
(part 4) runs on the player's machine, and the interpreter stays as the
reference and the fallback.

## The libraries, and how they arrive

`CMakeLists.txt` fetches what it needs with CMake's `FetchContent`, pinned
to fixed versions:

| Library | What for |
|---|---|
| **MIR** | the C compiler and code generator the recompiler uses at run time (with our patches, chapter 4d) |
| **Musashi** | the sound board's 68000 |
| a Z80 core | the drive board, and Scud's sound board |
| **stb** | reading and writing pictures |
| **SDL3** | the window, input, sound (taken from the system on Linux; fetched and built static for Windows and Android) |
| Vulkan headers | only when the system has none (as when cross-compiling) |

What you install yourself on Linux: CMake, Ninja, a C++20 compiler,
Python 3, git, SDL3, the Vulkan loader and headers, and `glslc` (from
shaderc, to compile the shaders).

## How our code does it

`build.sh` is short. It fetches the core (the git submodule `core/`,
core603's own repository) if it is missing, unpacks the ROMs if they are
missing or a zip changed, then configures and builds:

```sh
BUILD="${D2_BUILD_DIR:-build}"
cmake -S . -B "$BUILD" "${GEN[@]}" -DCMAKE_BUILD_TYPE=Release ${D2_CMAKE_ARGS:-}
cmake --build "$BUILD" --parallel
```

Two things in the CMake setup matter later:

- **`-ffp-contract=off` for the whole build.** GCC would otherwise fuse
  `a * b + c` into one fused multiply-add on machines that have one, and
  the interpreter would then round differently from the recompiled code.
  The two must agree to the bit (chapter 4a).
- **MIR is patched as it is fetched.** `MIR_PATCHES` lists our patches
  in order; CMake applies each one with `git apply`, and skips it if it is
  already applied. Their names go into the recompiler's kept-code key, so
  a new patch makes old compiled code be thrown away (chapter 4b).

### Windows: cross-compiled, no Vulkan SDK

`core/tools/build_windows.sh` builds Windows programs on Linux with MinGW-w64,
into `build-win/` (toolchain file `core/tools/windows/mingw64.cmake`):

- SDL3 is fetched and linked static, and the programs are linked
  `-static`, so the `.exe` needs no MinGW DLLs.
- Vulkan needs no SDK and nothing is linked: volk (a small MIT library)
  opens `vulkan-1.dll`, the loader every GPU driver installs, when the
  program starts and loads every function the renderer calls.
- A manifest (`core/tools/windows/app.manifest`) sets the UTF-8 code page (so
  folder names with accents work through ordinary file calls), DPI
  awareness and Windows 10+.
- What differs between the systems lives in `core/src/core/platform/`: sockets
  (`sock.h`), files (`fs.h`), environment (`env.h`), thread names and
  priorities (`threads.*`). Code elsewhere calls `plat::...` and does not
  include `windows.h`.

### Android: the NDK, then Gradle

`core/tools/build_android.sh` cross-compiles with the Android NDK (the pinned
version is `NDK_VERSION` in the script) for ARM64. Alone, it makes
`build-android/cab603_headless`, run on a phone over `adb` for tests.
With `--app` it also builds the app with Gradle (JDK 17) into
`build-android-app/cab603.apk`; `--release` signs it with the project's
key. Part 14 covers the app.

## Try it

**Linux, from a clean checkout:**

```sh
./build.sh                         # configure + build into build/
ctest --test-dir build             # the tests that need no game
build/cab603_headless --version
```

On our development laptop (a 4-thread i7-7600U) a build from nothing, the
fetches included, took 2 minutes 34 seconds; a rebuild after a change, a
few seconds. `ctest` runs two programs, `core603_tests` (the core's: `ppc`,
`fuzz`, `settings`, `arcade_look`, `fs`, `gpu_driver`) and `cab603_tests`
(Cab603's own: `settings`, `arcade_look`, `link`); each prints a line per
group and ends with `all passed`. The `fuzz` group runs 300 random PowerPC programs through
the interpreter and the recompiler and compares them (chapter 4a). The
version is `git describe`'s, for example `Cab603 0.1.12-3-g7d759e2`.

To build somewhere other than `build/`, set `D2_BUILD_DIR`:

```sh
D2_BUILD_DIR=/tmp/cab603-fresh ./build.sh
```

**With the game.** Put your zips in `roms/` before `./build.sh` (or import
them later, chapter 1b). Then a scripted run to a race, with no window:

```sh
mkdir -p out/s
build/cab603_headless --frames 3600 --out out/r --save out/s --no-sound \
  --press 1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-3600:gas
```

It ends with a summary: the speed (`3600 frames in 9.6 s (655% of real
time)` on the laptop, with the translated code already kept from an
earlier run), and a `recompiler:` line saying how much ran translated.
A new save folder starts with a new EEPROM, which the program makes a
single-cabinet one at frame 400 (chapter 8c).

**Windows** (needs `mingw-w64-gcc`; Wine to try the result):

```sh
core/tools/build_windows.sh             # -> build-win/cab603.exe, cab603_headless.exe
core/tools/build_windows.sh --package   # -> dist/Cab603-win64.zip
```

**Android** (needs the NDK, and JDK 17 for the app):

```sh
core/tools/build_android.sh             # -> build-android/cab603_headless (ARM64)
core/tools/build_android.sh --app       # -> build-android-app/cab603.apk
adb install -r build-android-app/cab603.apk
```

`-r` installs over the app already there and keeps its folder: the games
it made, the saves, the settings and the kept code. The first race after a
new build may be slow for a while, as the recompiler's kept code is made
again when the recompiler changed.

## What went wrong

!!! example "The cache that was never saved on Windows"
    The first Windows build ran, but every start compiled the game's code
    again. The recompiler wrote its block list to a temporary file and
    then called `rename()` over the old one. On POSIX that replaces the
    target; on Windows it fails when the target exists, so the temporary
    file stayed behind and the cache never updated. Now every such move goes
    through `plat::replace_file` (`MoveFileExA` with
    `MOVEFILE_REPLACE_EXISTING` on Windows, `rename` elsewhere), and a rule
    says: never a bare `rename`.

!!! example "`getenv` in the hot path"
    Under Wine the 3D scene took 90 seconds for 3600 frames, against 13.5
    on Linux. A few debug switches were read with `getenv` per polygon, per
    instance and per scan line, and Windows' C runtime is slow at it. Read
    once at start, the same run took 6.5 s under Wine, and Linux sped up
    too (9.5 s). The rule now: never `getenv` in per-frame or per-polygon
    code.

!!! example "The NDK's `PAGE_MASK`"
    The Android job in CI broke while the same script worked locally.
    GitHub's runner points `ANDROID_NDK_HOME` at its own NDK, whose
    `bits/page_size.h` defines a `PAGE_MASK` macro, and that macro broke
    the name `Bus::PAGE_MASK` in our CPU header. The script now uses the
    pinned NDK whenever it is installed, and the runner's only when not.

## Where the detail is

TECHNICAL.md: "The Windows build", "Rebuilding the app and putting it on
the phone", "The APK in CI and its signing key".
