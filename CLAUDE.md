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

**`../Reel603` is ours** (MIT, clean-room): our starting point; its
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

The full table, file by file: `docs/LAYOUT.md` (grep it for a name; never read it whole).

| Path | What |
|---|---|
| `core/` | core603, its own public repository, a git submodule: a core change goes there first ("Keeping core603 in sync"). `src/core/`: `cpu/`, `recomp/`, `board/`, `video/`, `sound/`, `platform/`, `app/` (the window's shell), `ui/` (menus), `tools/` (headless). It names no game |
| `src/games/daytona/`, `src/games/scud/` | the games: board hooks, patches, dome, HUD spread, lighting; Scud's graft, bowling, packs, course select |
| `src/games/cab_*` | Cab603's side of the core's interfaces: `cab_module.*` (`app::GameModule`), `cab_race.cpp`, `cab_link.cpp`, `cab_settings.*`, `cab_prepare.*`, `cab_rows.*`, `cab_link_pages.cpp`, `cab_headless.*` |
| `src/main.cpp`, `src/headless_main.cpp`, `src/net/` | the two programs `build/cab603`, `build/cab603_headless`; linked play |
| `src/games/android/`, `core/android/` | the Android app: the game's part, the core's template |
| `tests/`, `core/tests/` | CTest, no game needed |
| `tools/`, `core/tools/` | Cab603's tools; the core's, run from here (`core603.conf`): `fn.py`, `romtool.py`, builds, checks, MAME Lua |
| `guide/`, `release-notes/` | the public guide (MkDocs; a push deploys it); `vX.Y.Z.md` per release |
| `roms/`, `ref/`, `data/`, `cache/`, `build*/`, `out/`, `save/`, `dist/` | made or kept on this machine; not in git |
| `local/`, `CLAUDE.local.md` | the maintainer's notes, not in git: `HANDOVER.md`, `plans/` |
| `.claude/rules/`, `.claude/skills/` | area notes; skills `study-routine`, `check-exact`, `mame-reference`, `video-debug`, `token-check` |

## Keeping core603 in sync

(The maintainer, 2026-12-25; in full: `core/CLAUDE.md`, the section of that name.)
- **At the start of a task that changes code**: `git -C core status -sb; git -C core fetch -q; git -C core log --format='%h %s%n%b' HEAD..origin/main | grep -v '^$' | head -40`.
  Behind: bump first (`git -C core checkout main && git -C core merge --ff-only origin/main`),
  do what its `Games:` lines ask, build, run ctest, `check-exact` and `tools/dev/regress.sh`, commit the bump alone.
  Checks fail and it is no quick fix: go back to the old pin, say so in the hand-over, go on.
  Not for a docs-only task, not in the middle of a task, not just before a release.
- **A core change**: from `origin/main`, checked, committed and **pushed to core603 in
  the same session without asking**; then the bump here. Never leave a core commit only on this machine.
- **Pushing this repository** stays the maintainer's call, core603 always first: its pin must be on
  GitHub. `git config push.recurseSubmodules check` (set here; set it in a new clone) refuses otherwise.

## Core commands

```
./build.sh                                   # build (romtool first if the zips changed; the submodule core/ fetched if missing)
ninja -C build 2>&1 | grep -E "error|warning:"   # rebuild, errors only
mkdir -p out/s && cp ref/mame-nv-single/dayto2pe/eeprom out/s/eeprom.bin   # SINGLE EEPROM
build/cab603_headless --frames 3600 --shot-every 300 --out out/r --save out/s --no-sound \
  --press 1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-3600:gas   # to a BEGINNER race
core/tools/dev/fn.py ADDR [--set daytona2]        # one routine and its callers (never whole listings)
ctest --test-dir build                       # the tests without a game: core603_tests (the core's, built from core/), cab603_tests (tests/; CI on every push)
tools/dev/regress.sh [NAME...] [--accept]    # game-level runs against ref/regress/ (before a release; TECHNICAL 18); one at a time: a second waits (out/check.lock)
tools/build_ubuntu24.sh [--with-data]        # the package: shareable (no game data); --with-data: the maintainer's own
core/tools/build_windows.sh [--package]           # Windows, cross-compiled (MinGW-w64) -> build-win/, dist/Cab603-win64.zip
core/tools/dev/win_check.sh [import|race|jit|kept|window]   # the Windows build under Wine against Linux's
git tag -a vX.Y.Z -m "vX.Y.Z: ..." && git push origin main vX.Y.Z   # a release: needs release-notes/vX.Y.Z.md first (summary + New / Fixed / Changed; CI refuses without); CI builds and publishes; `vX.Y.Z-beta.N`: a pre-release (TECHNICAL 16 "Making a release")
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
   **Issues** (maintainer, 2026-12-28): at the start of every session, and again before the
   last reply, `gh issue list -R robotdevl1/Cab603 --json number,title,updatedAt,comments --jq '.[]|"#\(.number) \(.title) | \(.updatedAt) | \(.comments|length) comments"'`;
   compare with the **Issues seen** line in `local/HANDOVER.md`'s Current stage, tell the maintainer of
   any new issue or comment (one line each), then update that line. Tell only: no fix or answer unless asked.
3. **Keep the context small**: get facts from tools that print a few lines
   (counts, `head`, `tail`, `grep`), never raw dumps, long logs or listings;
   one contact sheet instead of many pictures; long searches and trace diffs
   in a subagent that returns only the answer. Long runs (MAME) in the background.
   Every request re-reads the whole context, so also: **independent commands go
   together** in one reply (or one Bash call); find the lines with `grep -n`, then
   read that range once (about 150 lines at most); past about 120k of context, finish
   the step in hand, hand over and advise `/clear`. Usage check: skill `token-check`.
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
