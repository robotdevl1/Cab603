# PROGRESS.md: what the project does, where it stands, what is open

The day-to-day log is kept by the maintainer outside the repository; this
file holds the features, the state and the open items.

## Goal

Daytona USA 2: Power Edition (Model 3 Step 2.1, `dayto2pe`) running natively
on PC, from a program that holds no part of the game: the player gives it
their own zips, and the program makes everything else on their machine.
Our own code only (CLAUDE.md). Linux first, Windows later.

## The features (the target)

What a complete port of this game should offer (goals partly set from other
projects' public feature descriptions; none of their code or technical docs
is used), plus our own:

- **The whole arcade game**: boot, attract, coin, course / car /
  transmission selects, rolling start, race with HUD and pit stops, GAME
  OVER, name entry, results; the arcade's TEST menu (F2 / F3).
- **The dome**: with `daytona2.zip` too, BEGINNER can be raced in Battle on
  the Edge's indoor speedway. Hold **VIEW** on the course select as BEGINNER
  is chosen: its flashing red corners turn **blue** while VIEW is held, and
  the race is in the dome. A menu setting, BEGINNER COURSE (OUTDOOR / THE
  DOME), swaps which one is the default (then blue = outdoor).
- **Picture**: our Vulkan renderer at any resolution; colours as the arcade
  (checked against MAME and Supermodel); anti-aliasing; motion smoothing
  (frames drawn in between the board's ~57.5 Hz for high refresh rates, with
  an ORIGINAL option).
- **Widescreen**, not stretched: ASPECT RATIO 4:3 / 16:9 (default) / 21:9
  (2.4:1) / 32:9; the 2D stays in the 4:3 middle with its outer columns
  carried to the sides; in a race the HUD spreads out (LAP and lap times
  left; POSITION, TRAFFIC, course map right; rev counter and speed in the
  middle; no further out than 16:9's sides); banners (ROLLING START!!, the
  results' place) cross the whole window; the title's and GENTLEMEN, START
  YOUR ENGINES' flames and checks reach the sides; **cars at the sides** are
  not left out (the game's 4:3 visibility test widened); `--hud-centre`.
- **Linked play over the LAN**: the Model 3 comm board modelled over
  UDP/TCP; HOST / JOIN in the menu, the host found automatically on the
  network (or typed); 2 to 8 PCs; the joining PCs use the host's race
  settings; `--link host|auto|ADDRESS`, `--link-port`.
- **Menu** in Reel603's style: PLAY / OPTIONS / QUIT, pause menu on
  Esc (RESUME, SETTINGS, MAIN MENU), the boot screens running unseen behind
  it, as fast as the PC goes (to the attract: Scud ~3 s, not 11). The **game's own logo** drawn from the player's ROM (the attract's
  title screen, at high resolution) with a thin **white outline**; our own
  background art; menu music from the arcade's music board (tunes the game
  itself never plays), decoded from the ROM. OPTIONS: display (aspect,
  fullscreen, menu colour yellow / blue / red), graphics, sound, controls
  (rebinding), GAME (the arcade's operator settings, kept in the EEPROM:
  difficulty, game mode, laps, country, vocal, attract sound, free play,
  wheel force, beginner course) and NETWORK.
- **Controls**: keyboard, pads, wheels (their own dead zone and steering
  range); the 4-speed shifter, VIEW, START (on a pad: a short press is
  START, a long press the pause menu); force feedback from the drive
  board's own program (a wheel's force, a pad's rumble; TECHNICAL 9c),
  tested with a virtual wheel only.
- **Voices** (issue #6): Daytona 2's pit crew twice as loud as in the game's mix, with a slider (2026-12-28).
- **Sound**: the two SCSP chips (68000) and the DSB2 MPEG music and voice
  board, on a thread of their own one frame behind the main CPU (2026-12-11:
  ~15% faster, the game's RAM unchanged; `M3_SOUND_INLINE=1` the old way).
- **Scud Race Plus** (ours): see stage 11.
- **Shareable**: first-run import of the player's zips (from `roms/`, the
  window, or the folders EmuDeck, RetroDECK and MAME keep them in); translation into a
  code cache on their machine; a portable Linux package; Windows.

## The stages (all done)

0. **Set-up** (done 2026-12-02): repo, docs, git identity, MAME reference.
1. **ROMs**: `core/tools/romtool.py` (later the same logic inside the program for
   the first-run import): identify chips by CRC for `dayto2pe`, `daytona2`,
   `scudplus` + `scud`; lay out `data/<set>/` as the board sees it (CROM
   fixed, CROM0-3 banked, VROM interleaved, sound program and samples, DSB2
   program and MPEG ROMs, drive board).
2. **Board, Step 2.1** (headless): copy Reel603's CPU and board in;
   add the 603ev at 166 MHz, the Step 2.x memory map and MPC106, the
   `0xC3000000` banked ROM window, the 315-5881 security chip (key from
   MAME's driver), the comm board's memories, the I/O board inputs; boot to
   the attract compared against MAME's snapshots (done 2026-12-02). The
   drive board moved to stage 6 (MAME does not run it either).
3. **Picture**: tile generator and Real3D Pro-1000 (larger memories, Step 2
   formats) in our Vulkan renderer; attract and a race against MAME and
   Supermodel; colours.
4. **Sound**: SCSP pair (from SegaBass) and the DSB2 (its 68000 and MPEG
   audio decoding).
5. **Recompiler**: PPC -> C blocks -> native code through an embedded
   compiler (MIR, MIT; x86-64 and ARM64) **on the player's machine**, cached
   in `cache/`; the interpreter checks it (lock-step comparison) and runs
   what it misses. A GCC build of the same C for profiling, developers only,
   never shared. Target: full speed on the 780M PC and on this laptop.
6. **Controls**: keys, pads, wheels, shifter, VIEW, START short/long,
   rebinding. The drive board's force feedback was left out (its commands
   are recorded; MAME only loads its Z80 ROM) and is open below.
7. **Front end**: SegaBass-style menu; logo with white outline from the ROM;
   background (ours); menu music from the ROM; OPTIONS incl. the EEPROM's
   operator settings.
8. **Widescreen and its fixes**: aspect ratios, HUD spread, banners, cars at
   the sides, motion smoothing; checked at 16:9 and 21:9.
9. **The dome**: our own study of both ROMs (how a course is chosen and
   loaded, which ROM pages and objects differ); serve Battle on the Edge's
   scenery for BEGINNER; VIEW held on the course select (blue corners); the
   BEGINNER COURSE setting.
10. **LAN link**: the comm board (MAME's `m3comm` as the reference) over the
    network, lock-step per frame, host discovery.
11. **Scud Race Plus**: (A) the same program runs `scudplus` on the shared
    core (Step 1.5 board, the Z80 DSB1 music board), with its widescreen,
    menu entry SCUD RACE PLUS, link play; then (B) a time-boxed study of
    racing Scud courses inside Daytona 2 (a course needs its racing line,
    collision, checkpoints, cameras and map in Daytona's formats as well as
    its scenery); report to the maintainer before committing to B.
12. **Release**: first-run import in the program, portable Linux package
    (Ubuntu 24.04 container: the developers' version exists, stage 5), Windows build, `docs/SHARING.md` audit (no game
    bytes in the program or the repo), a neutral public name.

## Status and next

- **From Reel603 (2026-12-23)**: its folder is `../Reel603` now (was `../SegaBassNative`).
  **core603 to take at the next bump**: its `main` 6848e15 (pushed 2026-12-23) draws
  a cut-out card's solid texels before any glass's depth ("solid texels under glass",
  its TECHNICAL 5: b46f9cc had taken the trees' reflections off Get Bass's lake), and a game
  may ask for bloom by default (`GameModule::bloom_by_default`; off unless asked).
  Tried with this project's seven races: RAM the same, at most 0.08% of a picture changed.

All twelve stages are done, and the Scud extras on top of them (Scud's
courses raced in Daytona 2 with their pits, the reverse courses, the special
cars and their START actions: TECHNICAL 15).

Tests (2026-12-16): `core603_tests` and `cab603_tests` need no game and runs in CI on every
push (the recompiler fuzzed against the interpreter, the interpreter's known
answers, settings, linked play over loopback); `tools/dev/regress.sh` runs
seven scripted races with the ROMs against recordings on the maintainer's
machine, plus the exactness checks (TECHNICAL 18).

Open:
- **The core split** (2026-12-20, the maintainer's decision): the Model 3
  core (CPU, recompiler, board, renderer, sound, menus' framework) is
  drawn apart from the games on it, to become its own project (core603)
  shared with the fishing game's port (Reel603); players see no change at
  any step. Step 1 (folders `core/src/core/` and `src/games/{daytona,scud}`,
  moves only), step 2 (the board's hooks), step 3a (the scene's hooks:
  the dome), step 3b (the cars' nodes: SUPER BEGINNER's toys, the
  special cars' camera, the car shadow) and step 3c (the scene's light:
  Scud's baked light and flames; the core's walk now holds nothing of
  Daytona's) and step 4 (widescreen: the HUD spread a hook the game
  supplies) done 2026-12-20, every check the same as before; step 5a
  (settings.ini: the games' own lines registered by Cab603) and step 5b
  (PREPARE's jobs and the logo run's board registered by Cab603) 2026-12-21,
  then step 5c (the menus' pages: the arcade look's frames, the games'
  rows, the course select and Link play as the game's own) the same day:
  the core's menus name no game. Step 6 (the programs: the window's
  shell is the core's `app::run`, the headless tool its `app::headless`,
  each around Cab603's `cab::Module`) done 2026-12-21, the recorded races
  byte-equal. Step 7 (the import reads the sets the game declares; the
  53C810's place is data from MAME's tables, the core names no set) done
  2026-12-21, the same. Step 8 (the tests in two programs, the core's and
  Cab603's; the Android project a template Cab603 fills; the list of
  what the core takes) done 2026-12-21: phase 1's steps all done. Then
  the last places the core named Cab603 (its name, version and credits in
  the menus, the settings file's first line, the Vulkan app name) came
  from the game, and the core links no game (2026-12-21). Phase 2 began
  the same day: the core is **core603**, its own public repository
  (https://github.com/robotdevl1/core603, history kept), and Cab603 takes
  it as the submodule `core/`; the recorded races byte-equal. The core's
  build scripts and hardware tools take a game's names from its
  `core603.conf` (Cab603 runs them as `core/tools/...`), and the core's
  findings and rules live there (`docs/TECHNICAL.md`, Cab603's section
  numbers kept), and its CI builds a small test app for Windows and
  Android. Phase 2 ended with v0.1.17 (2026-12-21, nothing a player
  sees; regress and the tests the same, the release's CI green). Next for
  the core: phase 3 (the fishing game on it) in Reel603.
  Since v0.4.2 (2027-01-02; released as **v0.4.3**, `release-notes/v0.4.3.md`): Textures: Arcade, the phone's default, as fast again as before v0.4.2 (core TECHNICAL 5y).
  Since v0.4.1 (2027-01-02; released as **v0.4.2**, `release-notes/v0.4.2.md`): VIEW buttons held together all reach the game, Daytona's secret views are back (issue #18);
  Window glare off keeps the whole rear window's shine in the near view (issue #17); no black left at the top
  of the dome's ceiling in the attract on a wide screen (issue #15).
  Far signs, trees and windows are drawn from the game's own smaller textures (Textures: Smooth and Sharp): the ADVANCED checkpoint sign reads whole (issue #19).
  Since v0.4.1-beta.1 (2027-01-01; released as **v0.4.1**, `release-notes/v0.4.1.md`): the attract whole in the dome: flag, white car, burning car, logo, no black in its ceiling (issue #15);
  CHALLENGE with the dome: its tunnel, the ramp into the oval and its course map are there, nothing missing or in the way where they join (issue #16);
  Motion blur keeps the long sparks of a scrape, they were smeared away (issue #14);
  Window glare off: no sun highlight on the windscreen from the driver's seat (issue #10).
  Change view (the pad's Y) also stops at the second in-car camera, in both games (Daytona's driver's seat).
  Since v0.4.0 (2026-12-31): Scud's own race tunes with the announcer Dennis too (issue #11); the Hornet keeps its body in a crash in the dome
  and on Scud's courses (issue #13); **Settings > Window glare** (issue #10); on Android the process ends with the app (issue #12: waits for the reporter).
  Since v0.4.0-beta.4 (2026-12-30): **Settings > Reset to defaults** (asks first; the page's rows only; core TECHNICAL 5a).
  Since v0.4.0-beta.4 (2026-12-30): **Volume up to 200**, peaks held instead of clipped (issue #6; core TECHNICAL 6 "Volume above 100").
  Since v0.4.0-beta.4 (2026-12-30): **the grass slows the car on Scud's courses** (issue #9; the paved strips beside the road do not; TECHNICAL "Run-off slows the car").
  Since v0.4.0-beta.4 (2026-12-30): **motion blur leaves the player's car sharp** in a burnout, a spin or a wall hit (core TECHNICAL 5b "Smoothing: a burnout taken for a cut", 5t).
  Since v0.4.0-beta.4 (2026-12-30): **the roadside signs on Scud's courses are knocked over** by every car, with Scud's own sounds (issue #9; TECHNICAL "The roadside signs").
  Since v0.4.0-beta.2 (2026-12-28): **motion blur on AMD's Windows driver** (issue #8: noise; beta 3's trial fix failed; since v0.4.0-beta.4 the HUD's 3D is drawn apart there; not reproduced here, confirmed fixed by the reporter 2026-12-30, 3D at 100% and 67%; core TECHNICAL 5i).
  Since v0.4.0-beta.1 (2026-12-28): **Daytona's roads as bright as the arcade's** (issue #7; Settings > Full sunlight, on by default; TECHNICAL "Daytona's light past white") and the road's fine grain (microtextures, core TECHNICAL 5x).
  Since v0.3.1 (2026-12-24): **a wet road** (Settings > Wet road, off by default; TECHNICAL "The wet road"; good on the 780M PC, 2026-12-30); **headlights** in the dark parts of Scud's courses (Settings > Headlights, off by default; TECHNICAL "Headlights"); a **sound test** (Settings > Sound test: every tune, 608 effects of Daytona 2 and 157 of Scud); **motion blur** (Settings > Motion blur: Off, Low, High; off by default; core TECHNICAL 5t; good on the 780M PC, 2026-12-30: MEDIUM's temple holds there at Quality High with wet road, headlights and reflections, blur off; at Highest it fell under 50 a second), smooth motion keeps a car's
  wheels on it as it sweeps past the camera, and the rivals no longer stand still for a frame (core TECHNICAL 5b);
  **reflections in the cars' paint and glass** (Settings > Reflections, off by default; any GPU; TECHNICAL "Reflections in the cars' paint";
  under a roof they show the roof, not a blue sky; open: SUPER BEGINNER's toys have none), the dome's glass roof no longer pops in after the waterfalls (TECHNICAL 12 "The roof closing over the closed roof");
  the menus keep the game's font at 4K (core TECHNICAL 2t); SUPER BEGINNER's win replay with the rocket is no longer black twice
  (TECHNICAL 15 "The win animation: a shot never recorded was black"); Scud's courses have no holes in the sky or
  beside the road off the racing line, and their water and flags no longer skip there (TECHNICAL 15 "Holes and skipping water off the line").
  Since v0.3.0 (2026-12-24; released as **v0.3.1**, `release-notes/v0.3.1.md`): the replay after a win on Scud's courses without rivals or walls in the camera,
  the staff roll's logos once in a wide window, a racing driver for tests and videos (`--race`), **whole live shadows** (the sides of a car the eye does not see cast too; TECHNICAL "The cars' live shadows").
  Since v0.2.0 (2026-12-23; released as **v0.3.0**, `release-notes/v0.3.0.md`): **the CRT look** (core TECHNICAL 5p),
  Resolution 384p and 240p, HDR white to 800 nits, **Settings in sections**, the replay after a win on Scud's courses,
  TIME ATTACK's HUD wide, no stray dark patches from the pit crew and the driver with live shadows (TECHNICAL "The cars' live shadows").
  Since v0.1.19 (2026-12-22; released as **v0.2.0**, `release-notes/v0.2.0.md`): **two frames in work** (the CPU makes a picture while the
  GPU draws the one before: core TECHNICAL 5l; the laptop's race 44 to 55-68 pictures a second;
  the SER8 holds 60 with ambient occlusion High), the dome's roof no longer goes out or pops in in the corner after the
  waterfalls, and the waterfalls run evenly on any line (TECHNICAL 12 "The roof's panels" and the two after it), **live car shadows** (Settings > Car shadow: Arcade,
  Live, Live high; Arcade by default, as before; the cars set down on the road; the old flat shadow
  under the player's car is gone), far cars no longer warp in smooth motion (core TECHNICAL 5b; shadows: TECHNICAL "The cars' live
  shadows"; open: cars on each other), **one Quality choice** at the top of Settings (Lowest to
  Highest, or Custom), **Bloom off by default** (a saved setting is kept), **Back on the main menu goes to the title** and there
  asks before quitting, PREPARE's long list fits its panel (core TECHNICAL 5o), **cars far away keep their full model** (no
  change of colour or detail in sight) **and are drawn all the way** (no more appearing half way round
  BEGINNER's banked corner; TECHNICAL 10b), **the start line takes the cars' shadows** (core TECHNICAL 5k), **the
  player's car no longer floats down Scud's steep roads** (TECHNICAL 15), **Ambient occlusion** in Settings (Off, Low,
  Medium, High; off by default, as before; core TECHNICAL 5j), **HDR** (Settings, only where the screen is in HDR
  mode; off by default; core TECHNICAL 5m; seen on the maintainer's TV, works well), **3D resolution** (50-200% of the
  picture; the HUD and the menus stay at full size; 100% as before; core
  TECHNICAL 5i), and before it core603 4617d2c (the renderer's
  groundwork for new effects, nothing to be seen; the game's fades to white and
  black now take the tile layers too). Before it 1e0f264 (scroll fog: Battle on
  the Edge's sky through the dome's roof hazed, TECHNICAL 18). Before it cf2142c: what the
  fishing game needed, nothing a player of these games sees.
- **Two bugs reported by a player** (a YouTube comment, 2026-12-21): (1) the
  Hornet's own engine not heard, the same with the other cars' in-car view:
  **fixed 2026-12-22**, released in v0.1.19: the main layer of
  the player's engine was read from the wrong half of the sample ROM
  (core TECHNICAL 6 "The sample ROM's upper half"); the
  maintainer listened: better. (2) On Daytona USA 2 + Scud Race,
  picking a Scud course starts BEGINNER (day) instead: **answered
  2026-12-22, no change**: every course loads as picked by keys, D-pad or
  a stick held; a pad's stick let go before the pick puts the light back
  on BEGINNER DAY, as on both games' own selects, where the wheel is held
  at the course (TECHNICAL 15 "A picked Scud course..."). The likely
  cause; the player has not confirmed it.
- **The win animation on Scud's courses**: done 2026-12-23 (TECHNICAL 15), seen in the
  window and wide; rivals no longer drive through its cameras. Open: black moments on SUPER BEGINNER
  with the rocket; not yet seen after a full-length race.
- **The checkpoint sign on MEDIUM** (issue #5, 2026-12-22): a player sees its
  lettering "glitched out" by the pirate ship. Not reproduced (the laptop's
  Intel GPU): 4:3 and wide, Smooth motion half way, the three texture
  filters and the window all draw it right. Asked the player for a picture,
  version, GPU and settings; no answer, closed 2027-01-02. Probably issue #19's
  broken letters (the same course's signs), fixed in v0.4.2.
- **Each game started by a front end** (issue #4, 2026-12-22): `--game SET
  --no-menu` (README "Get playing"), in v0.1.18.
- **Custom GPU drivers on Android** (issue #3, 2026-12-20): on Snapdragon
  (Adreno) phones, a player-installed Vulkan driver (Mesa's Turnip, or a
  newer Qualcomm one) loaded through libadrenotools in place of the
  phone's own, picked in Settings, the system driver the default and the
  fallback. Mali phones too since 2026-12-20 (after v0.1.15; the issue's
  reporter asked): community PanVK builds for Mali's own kernel driver
  (`mali_kbase`) exist, loaded the same way (libadrenotools' hook is not
  Qualcomm's); released in v0.1.16, experimental: not yet tried on a
  Mali phone (we have none; asked the reporter). First the
  renderer's Vulkan calls move to loaded function pointers (every
  platform): done 2026-12-20 (volk; nothing links
  libvulkan now). The picker and libadrenotools: done 2026-12-20
  (Settings > Display > GPU driver / Install / Remove; a driver that
  fails or crashes falls back to System; Turnip v26.0.0 R8 runs on the
  Pixel 3, Vulkan 1.3 path). Frame times (one race frame drawn over):
  Turnip 1.7-1.9x faster on heavy settings (4x MSAA, 2160x1080); on light
  ones the phone's clock governor decides (TECHNICAL 17). Released in
  v0.1.15 (2026-12-20). A race under Turnip in the app driven by
  the maintainer on the Pixel 3: fine.
- **The guide** (2026-12-17): a website teaching how Cab603 works and was
  built, for a reader who knows C++ but not emulation: MkDocs Material from
  `guide/` on `main`, published to GitHub Pages
  (https://robotdevl1.github.io/Cab603/) by CI on every push to `main`
  since the repo went public (2026-12-17); chapters added as they are
  written. Every TECHNICAL finding is mapped to one of
  about 40 chapters; written fresh where nothing exists yet (the PowerPC
  interpreter, a beginner's map of the board, a glossary). The skeleton
  is built (2026-12-17): every chapter a stub naming its TECHNICAL
  sections, built `--strict` and checked in CI. The two pilot chapters
  are written (2026-12-17: 1a build and run; 4a-4d the recompiler), every
  "Try it" run for real; reviewed by the maintainer, then the rest in
  parts order: written so far 0a, 1a-1c, 2a-2c (the board map, the boot,
  MAME as the reference), 3a-3b (the interpreter, the poll-loop skip),
  4a-4d, 5a-5f (the tile generator, the scene walk, the Vulkan
  renderer, the window's threads, motion smoothing, the modern look),
  6a (the sound), 7a-7b (inputs and wheels, the drive board and force
  feedback), 8a-8c (menus and settings, the arcade look and PREPARE,
  the EEPROM), 9a-9b (widescreen and the HUD spread), 10a (the dome),
  11a (linked play, with the Link play menus for players), 12a-12g (Scud
  Race Plus on the core, the graft, Scud's scenery packs, our course
  select, the race on a Scud course, SUPER BEGINNER's bowling and toys,
  the special cars and mirror courses), 13a (the import and what may
  ship), 14a-14c (Android: the build and Vulkan 1.1, the app, speed and
  heat), 15a-15c (tests, CI and releases, debugging tools) and the
  appendix (the tools, every `M3_*` switch, a commands cheat sheet):
  every page written (2026-12-19). From here a change that alters a
  finding updates its chapter in the same commit.
- **Force feedback** (a wheel's force, a pad's rumble) from the drive
  board: built and checked with a virtual wheel (TECHNICAL 9c4); Scud
  Race Plus's board runs its own program the same way (TECHNICAL 9c5).
  The maintainer has no wheel, so a real wheel's feel (its direction, the
  spring's steadiness, the shaker's strength) stays unchecked until a
  player with one reports it; wheels were tested only with a virtual one
  (`core/tools/dev/vwheel.py`). A real pad's rumble is still to be tried.
  Fixed (2026-12-19, GitHub issue #1, a Guillemot wheel on Linux's
  `iforce` driver felt nothing): infinite effects reached that driver as
  0 ms, and refused updates were dropped; effects are now 30 s, run again
  every 20 s, a refused update sent again (TECHNICAL 9c7). Waiting on the
  player's report.
  Fixed (2026-12-17): a coin in the first ~11 s after power-on, before the
  drive board was ready, left its gain at full (1.00 instead of MOTOR
  POWER's 0.80) for that game; the board now holds such commands until it
  is ready (TECHNICAL 9c6).
- **Daytona USA 2 + Scud on the main menu's Game row** (the maintainer,
  2026-12-15): the Game row has three choices, Daytona USA 2, Scud Race
  Plus and Daytona USA 2 + Scud (Daytona with Scud's courses on its
  select); Game options' Courses row is gone, Scud start shown there only
  with + Scud; each choice shows a short description and the zips it
  needs (TECHNICAL 10c "Daytona USA 2 + Scud on the Game row").
- **One Play row** (the maintainer, 2026-12-16): the Game row is now the
  main menu's Play (left / right pick the game, Start plays it), the old
  Play button gone; Music 100, Effects 100 and Engine 50 by default (the player's own engine has its slider since 2026-12-22; core TECHNICAL 6) (TECHNICAL 10c
  "The Play row").
- **Scud's courses on Daytona's own course select** (decided 2026-12-15):
  our separate screen gives way to PE's select with Scud's five cards in
  place of its four (its layer 2), Daytona's timer, Scud's select tune,
  the lit course's photo as the background, and Daytona's "course decided"
  screen with the Scud card's map (TECHNICAL 15 "PE's course select, layer
  by layer"); the turning car hidden with the checker, so the photo shows
  whole (decided 2026-12-15). Done (plan steps 1-5): the board runs Daytona's
  select under ours, timed by Daytona's timer, its cards, badges, bracket,
  checker and car hidden (TECHNICAL 15 "Over Daytona's own select, the
  board running"), and Scud's cards, brackets and panel drawn at the
  game's pixels over it, the wheel lighting the course at its place, the
  select staying up while a pick's scenery is made (TECHNICAL 15 "The
  screen at the game's pixels"); the photo behind, "course decided" shown
  and Scud's map on Daytona's map flight and car select badge, Daytona's
  announcer heard under Scud's tune, the wheel and stick lighting the cards
  Daytona's way (TECHNICAL 15 "Daytona's voice at our select", "Our select
  steered as Daytona's"); the announcer calls Scud's MEDIUM and EXPERT
  as Daytona's own (TECHNICAL 15 "The announcer calls the Scud course").
  Checked across 4:3 / 16:9 / 32:9, 720 lines drawn in a 1080 window,
  keys, a virtual wheel, the timeout, the mirror, a second credit,
  `M3_SCUD_COURSE`, linked play (Daytona's own select there; a stale sound
  swap fixed), the phone at 720 lines (TECHNICAL 15 "Our course select
  checked"). Waits: a real pad stick, the announcer by ear.
- Scud EXPERT: a small part of the far scenery reported missing on the
  780M PC; not seen headless (the pit checked), place not known: set
  aside (the maintainer, 2026-12-15) until it is seen again (an F10 dump
  there).
- At some widths the picture's outermost column of pixels at each side is a darker
  one on the 2D screens (seen headless at 1008x384 and 1536x432;
  not at 768x432 or 1008x432): not looked into (2027-01-02).
- Optional: a setting to hide the small plain yellow triangles among a scrape's
  sparks (issue #14). They are the game's own, so shown by default (2027-01-02).
- Reflections (Settings > Reflections): the pale haze over the paint is gone
  (2027-01-02, core TECHNICAL 5s), fainter from behind: to be looked at on the
  780M PC. Ray traced reflections are too slow there (at least 4.8-13.6 ms more a
  picture at 1080p): shelved, on core603's branch `ray-reflections`.
- To be looked at on the 780M PC: the specials' tuning (boost cap 350 km/h,
  the hit's slowing x0.5, the sounds' level, the shell's reach); bugs 13 and
  14's lit board (blink, or solid); the attract's fence (fixed again
  2026-12-14: translucent layer 0 kept nearest, TECHNICAL 5), THE HEAT
  IS BACK's landing and car select's doubled plate in widescreen (fixed
  2026-12-14, and again 2026-12-16 for many moves, TECHNICAL 11 "Only marquees are drawn whole"); MEDIUM's AI
  bumping (`AI_PACE` in `scud_graft.cpp`). The spark light: approved.
- The maintainer's report of 2026-12-14: the player car's wheel drawn
  wrong in the pack after the green flag: the smoothing matched the front
  wheel to the rear one, fixed (TECHNICAL 5b); the in-car windscreen kept
  as Supermodel draws it (the maintainer's choice).

- **The menus "in game"** (2026-12-14 to 12-15, merged into `main`): the
  title, main and pause menus in the game's own look: its 8x16 font (found
  in the tile RAM, TECHNICAL 10c, made on the player's machine like the
  logo), a title picture drawn again from the attract's action at the
  window's own size (a still with slight movement, not the live attract),
  the game's panels and chequered band; the only look in the end (today's
  goes once every screen has moved over). Chosen: frame 1990 of the attract for the title (cropped:
  less road, the logo in the sky above the cars), the game's
  8x16 font for every menu (toggles and sliders from its characters).
  Made so far (2026-12-14): the font and the title picture, from the
  logo's run on the player's machine, and the title screen drawn with them
  (the picture at the window's size, PRESS START BUTTON in the game's
  font); the pause menu and the pages opened from it (Settings, Game
  options, Controls) in the game's font, in a panel beside the pause list;
  then (2026-12-15) the main menu and its pages, PREPARE, the first start's
  ROMs and the Courses pop-up; Scud Race Plus in the same look (its ROMs
  hold the same font; its title picture from its own attract, frame
  1970, drawn without bloom or shine); the race greyed under the pause, a page's
  rows cut at its panel's edges while scrolling; checked at 4:3, 16:9 and
  32:9, from a fresh folder and on Windows (Wine); merged into `main`
  with README pictures (2026-12-15). After the SER8's first test
  (2026-12-15): the menus' own picture and the animated background gone
  (the title picture, darker, or black); the first start's ROMs screen
  (each game's zips named, on one screen) stays until the game's font is
  made (~frame 2000 of its logo run, a % shown, the other jobs waiting);
  pages open without a fade; free play the default (both games). The menus drawn
  at the screen's own pixels whatever the race's resolution (Android's 720
  lines; checked on a Pixel 3 with a debug build). A small pop (made in code) when a
  game's logo, just made, appears (2026-12-15). Open: a release build
  for the phone, the SER8 again.

- Android (on `main` since 2026-12-13; built by CI with the other packages): on a Pixel 3 the races run at ~97.5% of
  the arcade's pace from a cool phone (TECHNICAL 17 "Full speed, stage
  2"); over 21 minutes 98.3%, but from ~15 minutes the heat (gold cores
  at ~60% of their clock) slows the race to ~87% (TECHNICAL 17 "stage
  2b"); block linking took the race's board from 11.7 to 11.0 ms a
  frame (TECHNICAL 17 "stage 5a"); the recompiler's helpers inlined
  (TECHNICAL 8 "The helpers as macros") made the laptop's race 12% faster
  but the phone's no faster (MIR's ARM64 code is long: no byte
  reverse, masks built by extra moves; TECHNICAL 17 "Why the inlined
  helpers did not help on ARM64"); the code-hit test with two lookups
  took it to 10.7 ms (TECHNICAL 8 "The code-hit test with two lookups")
  and our patches to MIR (logical immediates in its ARM64 back end, then a
  byte-swap instruction, `rev`) to 10.2 and 9.0 ms (TECHNICAL 8 "Logical
  immediates in MIR's ARM64 back end", "A byte-swap instruction in MIR"; still not
  enough when hot); fewer block entries (TECHNICAL 17 "Block entry on
  ARM64 after steps 1-3"): the poll skip now takes rotated wait loops and
  the chain runs through loops it never takes, 8.8 ms (TECHNICAL 8 "The
  poll skip for rotated loops"); blocks that run on past a branch not
  taken cut the calls by 17% but not the time (TECHNICAL 8 "Blocks that
  run on past a bc not taken"; not kept); a multiply-add's NaN result now
  follows the PowerPC (the first NaN operand A, B, C) in the interpreter
  and the translated code alike, ~1% on the phone (found as a Scud check failure
  on ARM64; TECHNICAL 8 "Scud on ARM64: a NaN's sign"). Started while the
  phone is locked, the app now waits for its window (it crashed before).
  Scud's scenery packs are the same bytes on every system, and Daytona on
  Scud's five courses runs on the phone as on the PC; our course select works
  in the app.
  The ROMs are mapped from their files (every system: the board's heap
  ~200 MB smaller), so the 4 GB Pixel 3 now makes SUPER BEGINNER's pack in the
  app and races it; MEDIUM and EXPERT race there at ~93% of the arcade's pace,
  Scud Race Plus itself at full pace. Phones with 8 GB or more are the target;
  speed on the Pixel 3 is no longer the aim.
  Next for Android: the maintainer's test with a pad (Scud's courses, Scud
  Race Plus, sound). The release APK's signing key is made and in CI
  (2026-12-14).
  Linked play checks the Cab603 version (2026-12-14, protocol 4): every PC in
  a race runs the same one, a player on another is told which; the version
  is shown on the title screen and Link play. Tried between two machines
  (2026-12-16, v0.1.11): the laptop hosting, the Pixel 3's app joining over
  Wi-Fi, one two-car BEGINNER race (TECHNICAL 17 "Phase 5"); a whole
  8-lap race with the laptop's window hosting. Scud Race Plus crashed the
  Android app after ~3.5 minutes (a MIR ARM64 bug, fixed 2026-12-16, released in
  v0.1.12); a whole Scud race not yet driven (our autopilot can't).

The picture's effects (the maintainer, 2026-12-26) are done: the wet road and the headlights are settings, off by default; soft smoke and sun shafts
were looked at and left out (the game's puffs already fade at their edges; the sun never stands in the race's picture; core TECHNICAL 5w).

Optional, for later (not planned):
- A Mac version (Apple Silicon; looks possible with MoltenVK, nothing built
  yet): waits for a Mac to test on, after a current Android handheld.
- AI cars that overlap pushed apart (Daytona's own AI cars pass through
  each other; seen most with SUPER BEGINNER's toys). New behaviour: plan
  first.
- A tone curve for the lighting (looked at; no need shown).
- The CRT look (Settings, off by default; core TECHNICAL 5p; Trinitron, JVC, line count, gaps, curve and 384p / 240p since
  2026-12-23): perhaps the menus kept clean of it.

## Decisions and why

- **Translate on the player's machine**: a build-time recompiler would put
  Sega's code in the program, which then could not be shared. Daytona 2's
  166 MHz CPU is ~2.5x Bass's 66 MHz, which an interpreter only just runs at
  full speed on a low-end laptop, so a recompiler is needed; it runs at first
  launch, into a cache. MIR (MIT) is the embedded compiler (x86-64, ARM64).
  The interpreter stays: the reference for the recompiler and the fallback
  for code found late (e.g. code copied to RAM).
- **The compiled code kept between starts** (maintainer, 2026-12-12): the
  first start compiles the game's blocks (~50 s on a phone, ~40 s on a
  laptop); their machine code is then kept on the player's machine
  (`cache/<set>/code-<os>-<arch>.bin`, never shared) and loaded in under a
  second at later starts. The generated code refers to nothing outside
  itself, so it runs wherever it is loaded; a block whose code is not like
  that is simply compiled again (TECHNICAL 8 "The kept code").
- **The sound one frame behind, on its own thread** (maintainer,
  2026-12-11): on every platform, as there was no downside beyond older
  recordings no longer matching: runs still repeat exactly, the game's RAM
  after a race is the same as inline in all three games, and the sound is
  ~17 ms later, which can't be heard. It makes the phone faster and the PCs
  ~15% faster. `M3_SOUND_INLINE=1` keeps the exact old timing for MAME
  comparisons.
- **The 3D scene built on its own thread** (2026-12-11, Android phase 5b):
  the 3D is shown one board frame (~17 ms) after the 2D layers it came
  with, which is not seen; on the Pixel 3 it took a race from 37-44 board
  frames a second to the arcade's 57.5. `M3_SCENE_INLINE=1` keeps the old way.
- **The texture filter compiled into the 3D shader** (2026-12-11, Android
  phase 5c): each filter setting gets its own pipelines, so the shader holds
  only that filter's code. Same pictures everywhere; on the Pixel 3 the
  arcade filter's picture went from ~35 ms of GPU time to ~12 ms (race
  pictures 20 -> 32-34 a second). Changing the filter remakes the pipelines.
- **Reel603's code copied in** (our own earlier Model 3 project, MIT),
  not a shared library yet; a shared Model 3 core can be split out later.
- **Scud Race Plus**: (A) the game itself first, (B) its courses in
  Daytona 2 studied after the dome.
- **Name**: Cab603, so that no game's or company's name is the project's
  own (TECHNICAL 16 "The project's name").
- **Linux first, Windows in stage 12.**
- **The Hornet's handling stays the game's own** (it slides about twice
  as much as the NORMAL car, matched against MAME); no gentler option.
- **AI cars may overlap, as in the game**; pushing them apart is only an
  optional idea for later.
- **MAME is the reference we adapt from** (BSD-3, compatible with MIT);
  **Supermodel is read and run only** (GPL-3).
- **Tests in two tiers** (2026-12-16): CI can have no game, so it runs only
  what needs none (`core603_tests`, `cab603_tests`); the races run on the maintainer's machine
  against recordings kept there (`tools/dev/regress.sh`), before a release
  and after CPU, board or renderer changes, not on every commit. Few fine
  tests of the look, which would break with every change made on purpose.
- **MSAA stays; no SMAA** (2026-12-22): measured, 4x costs 5-7.5 ms on the laptop and
  0.8 ms on the 780M PC; a filter over the finished picture would save little and lose
  fence posts, thin bars and far cars (core TECHNICAL 5n).

## Open problems

- **To consider later: Android 10** (asked on YouTube, 2026-12-30). Older than what we support: Android 12 (API 31) is the least, Android 10 is API 29.
  Not looked into yet: what in the app needs 31, and whether phones that old have a good enough Vulkan 1.1 driver and the speed.
- (Fixed in Reel603, 2026-12-15: its tile stencil's bit
  order and `shots.lua`'s presses, as found here; TECHNICAL.md 3, 5.)
