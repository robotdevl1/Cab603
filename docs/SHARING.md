# What is shared, and why it holds no part of any game

Cab603 is shared as source (this repository, MIT) and as a
package (`tools/build_ubuntu24.sh`, `dist/`). Neither holds anything of
Sega's: the player gives their own ROM zips, and everything made from them
is made on the player's machine.

## Made on the player's machine, never shared

| What | Where | Made by |
|---|---|---|
| The unpacked ROMs (program, 3D models, textures, sound, music) | `data/<set>/` | the program's import (`core/src/core/board/romset_import.*`) from the player's zips |
| The game's code translated to native code | `cache/<set>/` | our recompiler (`core/src/core/recomp/`), as the game runs |
| The menu's logo, Scud's course pictures | `data/<set>/*.png` | from the game's own title and select screens |
| The dome and Scud's scenery packs | `cache/` | from a run of the player's game |
| Saves (EEPROM, backup RAM), settings | `save/` | the game and our menus |

The program never translates the game at build time: what runs is our
interpreter and recompiler, working on the player's ROMs.

## In the repository

- Our code (`src/`, `tools/`, build scripts), MIT.
- Third-party code with its notices (`THIRD_PARTY.md`): MAME 0.289 parts
  under BSD-3-Clause (the 315-5881 decryption, with its decompression
  trees; the MPEG audio decoder; the ROM list in `tools/romsets.json`, made
  from MAME's `model3.cpp`: chip names, sizes, CRCs and the 315-5881 key, as
  MAME publishes them), Musashi, the Z80 core, miniz, stb, fonts (Outfit,
  OFL).
- Maps of the program: addresses and our own notes on what lives there
  (`tools/dev/program_map.csv`, the patch places in `src/games/daytona/d2_patches.h`,
  the graft's table places in `src/games/scud/scud_graft.*`). The patches are
  single PowerPC instructions of ours, written from their fields; they go
  in only where the word already there is the one expected.
- No disassembly, no ROM bytes, no hashes of whole regions.

Not in git (`.gitignore`): `roms/`, `ref/`, `data/`, `cache/`, `build/`, `build-win/`,
`out/`, `save/`, `dist/`.

The README's pictures and clips (screens of the game, made with the
maintainer's own ROMs) are kept off `main`, on the orphan branch `media`,
which holds nothing else and is never merged.

## The checks

- **The repository and the programs**: `core/tools/dev/check_sharing.py`
  (needs the sets made in `data/`). Pieces of every made game file (32
  bytes at every 4 KB, not fills or counting runs) are looked for at every
  offset of each tracked file and of `build/cab603` and `build/cab603_headless`;
  runs of 16 or more bytes written as hex in tracked text are listed and
  looked for in the game files.
  Last run 2026-12-17 (for the guide's 13a): 73,593 pieces from 24 game files (dayto2pe,
  daytona2, scudplus); 244 tracked files, 4 programs and the APK: none found;
  8 KB of `crom.bin` planted in a scratch file was found at both its pieces.
  Hex runs: the 315-5881 decompression trees (MAME's, credited) and
  CMakeLists' commit tags and a download hash; none in the game files
  (29 runs on 2026-12-17, all the trees).
  (A counting run in Scud's program, 0x0169, 0x016A, ..., also sits in the
  fonts: why counting runs are skipped.)
- **The Android package**: `check_sharing.py` also opens
  `build-android-app/cab603.apk` and `dist/*.apk` and looks through every file
  inside the same way, and reports any named like game data (`.bin`, `.zip`,
  `data/`, `roms/`, `cache/`). The APK holds only our library, SDL's Java
  classes and our icon; the player's zips go in the app's own folder on the
  phone. Last run 2026-12-13 (the three packages from c2c7ed3): none found.
  CI (`release.yml`'s android job) has no game files: it checks only that
  nothing in the APK is named like game data.
- **The guide** (`guide/`, built to `build/guide-site`): CI runs
  `tools/dev/check_guide.py` (only `.md .svg .css .js` files under
  `guide/docs`, no hex runs of 16 bytes or more, no lines shaped like a
  disassembly listing) and `mkdocs build --strict`; on the maintainer's
  machine `core/tools/dev/check_sharing.py build/guide-site` looks through the
  built site against the game files (it takes folders). Last run 2026-12-17
  (the skeleton): 94 site files and 193 tracked files, none found.
- **The package**: `tools/build_ubuntu24.sh` refuses a shareable package
  with `data/` or `cache/` in it, any `.bin`, or pieces of a program ROM
  inside `cab603` (TECHNICAL 16). `--with-data` makes one with this machine's
  data for its owner only: never shared.

- **The Windows package**: `core/tools/build_windows.sh --package` makes
  `dist/Cab603-win64.zip` and refuses `.bin` files, `data/` or `cache/`
  in it, and pieces of a program ROM inside `Cab603.exe`.

## The name

The project, its programs and its packages are called Cab603: no game's or
company's name or trademark is the project's own (TECHNICAL 16 "The
project's name"). The games are named only to say what the program runs.
