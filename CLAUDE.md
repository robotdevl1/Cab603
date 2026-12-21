# CLAUDE.md: lasting knowledge for Cab603

Loaded on every request: keep it under ~150 lines. Area notes live in
`.claude/rules/` (loaded only with those files), procedures in
`.claude/skills/` (loaded when used). Start a session with `local/HANDOVER.md`'s
**Current stage** only (`sed -n '/^## Current stage/,/^## Done/p' local/HANDOVER.md`;
its **Hand-over** block first; `local/` is the maintainer's, not in git),
`git status`, `git log --oneline -5`; read TECHNICAL.md by section or
subsection as the task needs (`grep -n '^##' TECHNICAL.md`: big sections
have `###` / `####` item headings), never whole. The core's findings
(sections 2, 5, 6, 7, 8, 16, 17, same numbers) are core603's
`core/docs/TECHNICAL.md`, its rules `core/.claude/rules/`. Nothing important
may live only in a conversation. **Update README.md, TECHNICAL.md,
`local/HANDOVER.md` and this file (and the rules) on every step**
(maintainer's instruction); PROGRESS.md (public: features, status, open
items, decisions) when those change.

## The project

A native PC port of **Daytona USA 2: Power Edition** (Sega Model 3 Step 2.1,
1998; MAME `dayto2pe`): Battle on the Edge's (`daytona2`) dome as BEGINNER's
other scenery (VIEW held on the course select); true widescreen 4:3-32:9 with
the HUD spread; LAN linked play (the comm board over the network); a launch
menu with the game's logo from the player's ROM; SDL3 + our Vulkan renderer;
later Scud Race Plus (`scudplus` + `scud`) on the same core. Feature list and
stages: PROGRESS.md.

**A binary that can be shared**: the program holds **no part of any game**.
The player gives their zips; everything else (unpacked ROMs, the translated
code cache, logo, menu music, the dome pack) is made on their machine. The
game's code is **never translated at build time**: our recompiler runs on the
player's machine; the interpreter is the reference and fallback.

**Clean room** (maintainer's instruction, 2026-12-02): our own code, written from
how the hardware behaves (MAME, Supermodel, below) and the game's program
studied with our own tools. Other people's ports or recompilations of Model 3
games are not used: none of their code, tools, technical docs, layouts or
names, and their builds are not run for testing; a public description or a
video of one may be looked at as a picture of the target. Which local
folders this covers, and the reference paths: `CLAUDE.local.md` (not in git):
@CLAUDE.local.md

**`../SegaBassNative` is ours** (MIT, clean-room): our starting point; its
TECHNICAL.md has Model 3 findings.

References (read, run, compare; never committed):
- **MAME 0.289** (BSD-3), `/usr/bin/mame`: may be **adapted**, credit kept
  (`THIRD_PARTY.md`). Source: `ref/mame-src` (sparse: `src/mame/sega/`,
  `src/mame/shared/`, `src/devices/{cpu,sound,machine}`). `dayto2pe`,
  `daytona2`, `scudplus` are NOT WORKING there: judge by what it shows.
  `unidasm` (mame-tools) disassembles; use it through `core/tools/dev/fn.py`.
- **Supermodel** (GPL-3): a local copy of its source and its build (paths in
  `CLAUDE.local.md`). Read and run; **never copy or translate**; findings in our own words, checked.

## What may be shared

**May be committed:** our code (`src/`, `tools/`, build scripts), compatible
third-party code with notices, maps of the program (addresses and our notes:
`tools/dev/program_map.csv`; no disassembly, no ROM bytes, no hashes of
whole regions), docs in our own words. **Never:** ROMs or anything decoded,
extracted or translated from them (`data/`, `cache/`, `build/`, `out/`,
`dist/`, `ref/`, captures, screenshots, snapshots). Check a release is free
of game bytes (stage 12: `core/tools/dev/check_sharing.py`, `docs/SHARING.md`).
The one exception (maintainer, 2026-12-10): README pictures and clips live on
the orphan branch `media` (never merged into `main`; README links to
`https://github.com/robotdevl1/Cab603/raw/media/<file>`). The README keeps
the special cars, the dome's way in and other secrets as hints only.

Commits as `robotdevl1 <360178232+robotdevl1@users.noreply.github.com>`
(local git config; check `git config user.email`). **Public** on GitHub
(`robotdevl1/Cab603`, since 2026-12-17, the maintainer's call): a push
publishes, and a push to `main` touching `guide/` deploys the guide to
https://robotdevl1.github.io/Cab603/ (`guide.yml`; "we'll keep adding as
we go"). Before a push: `core/tools/dev/check_sharing.py` clean. `main` began
afresh on 2026-12-10 (one commit) to be published; the earlier history is the
local branch `private/history` (and `../Cab603-private-history.bundle`):
**push only `main`, never `--all`, never `private/*`**. Never anything
naming the maintainer (name, e-mail, home paths), never a `PROMPT.md`. Our code is
MIT (holder "robotdevl1").

## Layout

| Path | What |
|---|---|
| `core/` | **the core, core603**: its own public repository (`robotdevl1/core603`, MIT), a git submodule here (`git submodule update --init`; `-DCORE_DIR=../core603` builds against a working checkout; a core change is committed there first, then the submodule bumped; its CLAUDE.md). Its `src/core/` (plan `local/plans/CORE_SPLIT.md`): `cpu/` PowerPC 603 interpreter; `recomp/` (`ppc_emit` block -> C, `jit` MIR threads, `cache/<set>/blocks.bin`, kept code `code-<os>-<arch>.bin`, `mir-patches/` applied by CMake); `board/` (`model3.*`, devices, Real3D memories, 315-5881, comm board, drive board, import; rule cpu-board); `video/` (tile generator, scene walk, Vulkan renderer, bloom, shaders; rule video); `sound/` (SCSP, 68000, DSB2, DSBZ80); `platform/` (`sock.h`, `fs.h`: `make_dir`, `replace_file`, never bare `rename`; `env.h`, `console.*`, `threads.*`: new threads get `plat::name_thread`; `gpu_driver.*`, TECHNICAL 17; `windows.h` only in .cpp files); `app/` (the window's shell, step 6: `run.cpp` = `app::run(GameModule&, argc, argv)`: `main()`'s body, the game thread, the menus and pictures; `game_module.h` = `app::GameModule` (a game's hooks by thread) + `app::Shell` (what the shell lends them), `window.*` SDL + surface + Android's away watch, `roms_screen.*` the import, `scene_worker.h` the scene thread, `ui_script.h` `M3_UI_SCRIPT` / `M3_UI_SHOTS`, `slow_log.h`, `zip_copy.h`); `ui/` (menus, settings `save/settings.ini`, controls, logo, `prepare.*`, `game_font.*` + `title_picture.*` TECHNICAL 10c (their frames: `arcade_look.*`, the game registers), `state_dump.*` F10 TECHNICAL 9b3, `pop.*`, `force.*` drive motor to wheels and pads TECHNICAL 9c4); `tools/` (`headless.cpp` = `app::headless(GameModule&, ...)`, the body of `build/cab603_headless`, the game's part `app::HeadlessGame` in `app/headless.h`; `picture_file.h` the `.pic` files; `press.h` scripted inputs). CMake: `core603_board`, `core603_video`, `core603_ui`, `core603_app` (SDL) |
| `src/games/daytona/`, `src/games/scud/` | **Cab603's games** (CMake `cab603_game`, with `src/net/` and the version): Daytona's `d2_board.*` (its `BoardHooks`: `core/board/board_hooks.h`, set by `d2_attach` on every board), `d2_eeprom.h`, `d2_patches.h`, `race_extras.*` (`RaceExtras`, the scene walk's `SceneExtras`: `core/video/scene_extras.h`, set in `Scene::extras`; asks `dome.*`'s `DomePack`, draws SB's toys and the player's car shadow, lights a pack's course (probes, flames, baked light; holds the pack and its sky scroll); `RaceState` per window / run), `dome.*`, `light_bake.*`, `hud_spread.*` (wide HUD: `HudSpread`, the renderer's `WideLayout`, `core/video/wide_layout.h`, set by the shells), `drive.h` (test autopilot, `--drive F`); Scud's `scud_graft.*`, `scud_bowling.*`, `scenery_packs.*`, `course_pictures.*`, `course_select.*` (our course select: `cab::CourseSelect`, the core's `ui::GameScreen`). `src/games/cab_settings.*`: Cab603's own settings.ini lines (`cab::Options`, the core's `ui::GameLines`; TECHNICAL 18 "step 5a"). `src/games/cab_prepare.*`: Cab603's PREPARE jobs (the dome, Scud's pictures and packs) and the logo run's board (`cab::logo_board`; TECHNICAL 18 "step 5b"). `src/games/cab_rows.*`: Cab603's rows in the menus (`cab::Rows`, the core's `ui::GameRows`; TECHNICAL 18 "step 5c2"), with `cab_link_pages.cpp` (Link play and the lobby as the game's pages) and `cab_asks.h` (what they ask of the shell: one `ui::Request::Game`; "step 5c3"). `src/games/cab_module.*`: Cab603's `app::GameModule` (`cab::Module`: identity, set-up, the main thread's hooks), with `cab_race.cpp` (the game thread's and the picture's: graft, bowling, dome, scene, sound, sheets, publish) and `cab_link.cpp` (the lobby, the link at a restart; TECHNICAL 18 "step 6b"). `src/games/cab_headless.*`: Cab603's part of the headless tool (`cab::Headless`: the dome, Scud's courses, the makers, `--link`, `--drive`; "step 6c"). The core names none of these (phase 1 done; it links no game) |
| `src/main.cpp`, `src/headless_main.cpp`, `src/net/`, `src/version.h` | Cab603's programs: `main` (a few lines: `app::run` with `cab::Module`) = the window `build/cab603`; `headless_main.cpp` (`app::headless` with it) = `build/cab603_headless`; linked play (`link.*`: TCP star, lock-step per frame, UDP beacon, same version on every PC; `lobby.*`); the version, written by `core/tools/version.cmake` (`--version`) |
| `guide/` | the guide (MkDocs Material: `mkdocs.yml`, `docs/<part>/<ch>-*.md`, one page per chapter of `local/plans/docs-site.md`'s map); CI `.github/workflows/guide.yml` (`--strict`, `tools/dev/check_guide.py`, then GitHub Pages on a push to `main`); our words and drawings only |
| `tests/` | no game needed (CTest, `.github/workflows/test.yml`; TECHNICAL 18): `cab603_tests` (Cab603's own; `build/core603_tests`, the core's, comes from `core/tests/`: its settings lines, arcade looks, link); `test_main.h` from the core (`core/tests/`) |
| `core/tools/romtool.py` | zips -> `data/<set>/` (`romsets.json` from MAME by `core/tools/dev/mame_romsets.py`); the program's own: `core/src/core/board/romset_import.*`, `cab603_headless --import ROOT [ZIP|DIR...]`, byte-equal |
| `tools/dev/` | Cab603's own: `make_icon.py` (the app's icon -> `src/games/android/res/drawable`), `program_map.csv`, `scud_course.py`, `regress.sh` (game-level runs against `ref/regress/`, with the core's `regress_compare.py`; TECHNICAL 18), `check_guide.py` (the guide's check for CI) |
| `core603.conf`, `core/tools/` | what core603's tools (in the submodule, run from here) read of Cab603: programs' names, sets, EEPROMs, the race's inputs, the env prefix `CAB603_` (core603's README "The tools"). Its tools: `build_windows.sh`, `windows/`, `build_android.sh`, `romtool.py`, `dev/fn.py` (one routine + callers), `dev/jit_exact.sh`, `dev/mem_matrix.sh`, `dev/win_check.sh`, `dev/crom_touch.py`, `dev/check_sharing.py` (`docs/SHARING.md`; takes folders), `dev/check_regions.py`, `dev/mame_romsets.py`, `dev/vpad.py` (uinput pad for Supermodel; TECHNICAL 5d), `dev/vwheel.py` (uinput wheel for our window; TECHNICAL 9b4), `dev/drive_probe.cpp` (the drive board alone; TECHNICAL 9c3), `dev/kept_profile.py` (simpleperf samples to kept-code blocks, ARM64; TECHNICAL 17), `dev/pic_tilemap.py` + `dev/pic_font.py` (a `.pic`'s tile maps and the game's ASCII font; TECHNICAL 10c), `dev/regress_compare.py`, `mame/` |
| `tools/mame/`, `core/tools/mame/` | MAME Lua: Cab603's (Daytona 2's menus and RAM) `testmenu.lua`, `drive_replay.lua`, `link_single.lua`; the core's `shots.lua`, `trace.lua`, `region_samples.lua`, sound and UART probes |
| `core/android/` | the core's app template (Gradle: manifest, `org.core603.GameActivity`); the game fills it with `-Pgame.dir` = `src/games/android/` (`game.properties` id + activity, `res/` name + icon, `Cab603Activity`); SDL's Java and Gradle wrapper come from the fetched SDL source (TECHNICAL 17 "Phase 3", 18 "step 8") |
| `release-notes/` | `vX.Y.Z.md` per release, in players' words: a summary, then New / Fixed / Changed (the release's text; TECHNICAL 16 "Making a release") |
| `core/tools/build_windows.sh`, `core/tools/windows/` | the Windows build (toolchain file, manifest; TECHNICAL 16) |
| `tools/build_ubuntu24.sh`, `tools/package/` | portable Linux package -> `dist/` (no game data by default, checked; `--with-data` holds this machine's: never shared) |
| `roms/`, `ref/`, `data/`, `cache/`, `build/`, `build-win/`, `build-android/`, `build-android-app/`, `out/`, `save/`, `dist/` | made or kept on this machine; not in git |
| `local/`, `CLAUDE.local.md` | the maintainer's notes, not in git: `HANDOVER.md` (the hand-over and the full log), `plans/`, local paths and folders off limits |
| `.claude/rules/`, `.claude/skills/` | area notes (video, cpu-board, sound, ui); skills `study-routine`, `check-exact` (or all at once: `tools/dev/regress.sh`), `mame-reference`, `video-debug` (headless commands, `M3_*` switches) |

## Core commands

```
./build.sh                                   # build (romtool first if the zips changed; the submodule core/ fetched if missing)
ninja -C build 2>&1 | grep -E "error|warning:"   # rebuild, errors only
mkdir -p out/s && cp ref/mame-nv-single/dayto2pe/eeprom out/s/eeprom.bin   # SINGLE EEPROM
build/cab603_headless --frames 3600 --shot-every 300 --out out/r --save out/s --no-sound \
  --press 1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-3600:gas   # to a BEGINNER race
core/tools/dev/fn.py ADDR [--set daytona2]        # one routine and its callers (never whole listings)
ctest --test-dir build                       # the tests without a game: core603_tests (the core's, built from core/), cab603_tests (tests/; CI on every push)
tools/dev/regress.sh [NAME...] [--accept]    # game-level runs against ref/regress/ (before a release; TECHNICAL 18)
tools/build_ubuntu24.sh [--with-data]        # the package: shareable (no game data); --with-data: the maintainer's own
core/tools/build_windows.sh [--package]           # Windows, cross-compiled (MinGW-w64) -> build-win/, dist/Cab603-win64.zip
core/tools/dev/win_check.sh [import|race|jit|kept|window]   # the Windows build under Wine against Linux's
git tag -a vX.Y.Z -m "vX.Y.Z: ..." && git push origin main vX.Y.Z   # a release: needs release-notes/vX.Y.Z.md first (summary + New / Fixed / Changed; CI refuses without); CI builds and publishes (TECHNICAL 16 "Making a release")
python3 -m venv build/guide-venv && build/guide-venv/bin/pip install -r guide/requirements.txt   # once
build/guide-venv/bin/mkdocs build --strict -f guide/mkdocs.yml && core/tools/dev/check_sharing.py build/guide-site   # the guide -> build/guide-site
core/tools/build_android.sh [--app [--release]]   # cab603_headless for ARM64 -> build-android/, run over adb; --app: the APK -> build-android-app/cab603.apk (TECHNICAL 17)
```
More: the rules for the area being edited; the skills.

## How to work

1. **One task per session**: do it, test, update the docs, commit; then the
   user can `/clear` (cheap) rather than `/compact` (reads everything).
   Before the 5-hour limit is near, docs current and committed.
   **End every task with a hand-over** (maintainer, 2026-12-11): rewrite the
   **Hand-over** block at the top of `local/HANDOVER.md`'s Current stage:
   date and branch, what was just done (commit), **Next**: the one next task
   with its first commands and where its plan lives, and what waits on the
   maintainer; commit; the last reply says it is ready for `/clear`.
   **"continue"** (or "continue with PROGRESS", "carry on", ...) after a
   `/clear` means: read that block (and `git status`, `git log -3`) and
   do its Next task without asking again, unless it waits on the maintainer.
2. **Find out, don't guess**: MAME has the hardware (skill `mame-reference`);
   Supermodel second. Guesses are written as guesses.
3. **Keep the context small**: get facts from tools that print a few lines
   (counts, `head`, `tail`, `grep`), never raw dumps, long logs or listings;
   one contact sheet instead of many pictures; long searches and trace diffs
   in a subagent that returns only the answer. Long runs (MAME) in the background.
4. **Log every finding** in TECHNICAL.md, or about the core in
   `core/docs/TECHNICAL.md` (committed in `core/` first) (what, where, how found; own words;
   each under its own `###` heading so it can be read alone), program facts
   in `tools/dev/program_map.csv`; `local/HANDOVER.md` current after each
   step (Current stage under ~3 KB: one hand-over, open bugs, next; the old
   hand-over and finished items move to the top of Done); PROGRESS.md's
   "Status and next" when an open item opens or closes; plans for big work
   in `local/plans/` (their findings go to TECHNICAL.md);
   README when the player's view changes; this file and the rules when a
   rule, command or layout changes. Correct a wrong note at once.
   **The guide** (`guide/`, maintainer 2026-12-17): a change that alters
   a finding updates its written chapter in the same commit; every "Try
   it" run for real first (an Android device may be assumed); a game
   address only with the command to look at it (`fn.py`), never words,
   bytes or listings. A new or removed `M3_*` switch or tool goes
   into the appendix (`guide/docs/appendix/`) in the same commit.
5. **Test in the real program** and look at the pictures; say what was and
   was not checked. Test windows: short (`timeout`), `--size 960x540`,
   `--unthrottled` (maintainer's instruction). Never send XTest keys; a uinput
   game pad (never a keyboard) may drive Supermodel (the maintainer, 2026-12-07).
6. Architecture changes: plan first (plan mode), then build.
7. Commit after each step: one subject, plain English with specifics, the
   session's attribution lines at the end.

## Gotchas

- Python for our tools on this machine: `python-pillow` and `python-numpy`
  are installed (the maintainer, 2026-12-15): use them for picture and
  number work; ImageMagick (`magick`) and ffmpeg too.
- Development is on a low-end Intel laptop (i7-7600U, HD 620); the target is a
  Radeon 780M mini PC on a gaming Linux: aim speed and looks there, keep the
  laptop working. The exact machines: `CLAUDE.local.md`.
- A new EEPROM is LINK ID MASTER and waits forever in MAME; ours makes it
  SINGLE (`Model3::single_if_new`, 400 frames first; `M3_NEW_EEPROM=1` not).
  Tests keep starting from `ref/mame-nv-single` (PE), `ref/nv-ours/daytona2-single.bin`
  (BotE) or `ref/nv-ours/scudplus-single.bin` (Scud; TECHNICAL 14, 16).
- `cab603_headless` shots are the tile layers only; `--gpu` for the 3D.
- The window keeps saves per game (`<save>/<set>/`, a flat `<save>/eeprom.bin`
  copied into `dayto2pe/` once) and starts the last game played (`game =`).
- MAME's Model 3 runs do not repeat frame for frame; ours do.
- `dayto2pe` is a parent set (complete zip). `scudplus` needs `scud.zip`;
  `scud.zip`'s own program chips are Australian (irrelevant to `scudplus`).
- Supermodel's window reads back black under GNOME Wayland: run it on a
  rootful `Xwayland :7` and capture with `magick import` (TECHNICAL 5d).
- `Canvas::set_logo` / `set_pictures` / `set_title` / `set_game_font` mark the
  atlas stale (the scale kept): lay out after them, or their images stay old.
- Never `getenv` in per-frame / per-polygon paths (slow on Windows): read once.
- Main menu: logo top right, list on the left; a new page also goes in `FrontEnd::pages` (tabs).
- An AI line point's 4th float is the AI's target speed (not a heading); the graft keeps Scud's (TECHNICAL 15).

## Compact instructions

When compacting keep: the task in hand and its next step, the last finding
or failure (numbers, addresses), files changed and not yet committed, and
any decision the maintainer made. Drop tool output already written into the docs.
