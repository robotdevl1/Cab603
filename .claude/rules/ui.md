---
paths:
  - "core/src/core/ui/**"
  - "core/src/core/app/**"
  - "src/games/cab_module.*"
  - "src/games/cab_link.cpp"
  - "src/games/scud/course_pictures.*"
  - "src/main.cpp"
---
# Window, menus, controls (TECHNICAL 9, 10)

Test windows pop up on the maintainer's desktop: short (`timeout`), `--size 960x540`,
`--unthrottled` (maintainer's instruction). Never send XTest keys.

```
timeout 40 build/cab603 --save out/s --frames 400 --size 960x540 --unthrottled --shot-at 390 --shot-dir out/w
M3_UI_SCRIPT="2:Return,3:Return,12:Escape" M3_UI_SHOTS="1.5,10,13" timeout 20 build/cab603 --save out/s --size 960x540 --shot-dir out/ui   # --shot-dir's parent must exist (one level made)
M3_UI_SCRIPT="22.6:5,24.4:1,26.1-27.1:1,38.3-39.3:1,50.4-66:Up,25-40:F7" timeout 120 build/cab603 --save S --size 960x540 --frames 3800 --shot-at 3700 --shot-dir D   # the game by keys (T-U: held; T:=TEXT typed; PadStart: a pad's Start button; no --press, which replaces the inputs; arcade pace): F7 held at the select = the dome
M3_LOG_LATE=1 / M3_PRINT_SMOOTH_T=1 timeout 60 build/cab603 ...     # game thread late / smoothing fractions
M3_SCUD_COURSE=3 timeout 120 build/cab603 --save out/w --size 960x540 --unthrottled --frames 4200 --press 1300:coin,1400:start,2200-2260:start,2900-4200:gas --shot-at 3600 --shot-dir out/ws   # a fixed Scud course at Daytona's select, no screen (M3_MIRROR=1: mirrored)
printf 'game = dayto2pe\nscud_courses = 1\n' > out/cs/settings.ini   # the main menu's Game: Daytona USA 2 + Scud (with the PE EEPROM in out/cs/dayto2pe/)
M3_UI_SCRIPT="28:Right,29:Right,31:Return" M3_UI_SHOTS="27,30" timeout 90 build/cab603 --save out/cs --size 960x540 --unthrottled --frames 4600 --press 1300:coin,1400:start,2200-2260:start,2900-4600:gas --shot-at 4500 --shot-dir out/cs   # our course select (up ~24 s; MEDIUM); "28.5-31.5:1,31:Return": START's key held at the pick = mirrored (PadStart the pad's)
M3_UI_SCRIPT="8:Right" M3_UI_SHOTS="7,9" timeout 40 build/cab603 --save out/cs --size 960x540 --frames 1000 --press 300:coin,350:start   # our select over Daytona's at the arcade's pace (up ~6 s; it runs Daytona's own timer, so with --unthrottled it is over in ~2 s)
M3_UI_SCRIPT="28:Right,29:Right,31:Return" timeout 400 build/cab603 --save out/cs --size 960x540 --unthrottled --frames 9600 --drive 3000 --press 1300:coin,1400:start,2200-2260:start,2900-9600:gas --shot-at 4300,5900 --shot-dir out/csd   # the same, the autopilot steering (to RESULTS)
T=out/t1; mkdir -p $T/roms && ln -sf $PWD/roms/dayto2pe.zip $T/roms/ && cd $T && M3_UI_SHOTS_ROMS=0.8 timeout 40 $OLDPWD/build/cab603 --size 960x540 --unthrottled --shot-dir shots   # the first start's ROMs screen (no data/ there; shots/roms.png), then the title
M3_UI_SCRIPT="2:Return,3:Down,3.2:Down,3.4:Down,3.6:Down,3.8:Down,4:Return" ...  # main menu (one game) -> ROMs (looks in roms/ again)
M3_ROMS_DROP="2:$PWD/roms/dayto2pe.zip" ...                     # (first start's ROMs screen) those files dropped at 2 s
HOME=$PWD/out/nohome ...   # the import also reads the common ROM folders (~/.mame/roms here; TECHNICAL 16): an empty HOME tests roms/ alone (Windows: %USERPROFILE%, drives)
M3_UI_SHOTS_PREPARE=12,60 ...                                    # (first start) pictures of the PREPARE screen at 12 s, 60 s (shots/prepare.png, prepare_60.png)
build/cab603 --controllers; M3_LOG_PAD=1 build/cab603 ...               # pads and wheels
M3_LOG_PAD=1 core/tools/dev/vwheel.py --press "3-4:steer=0.5,5-6:gas,7:up" -- build/cab603 --save S --size 960x540 --unthrottled --frames 1200   # a virtual wheel ("cabinet:" lines; bindings jaxis0-@Cab603 virtual wheel...; the keyboard may be a joystick too)
SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1 M3_LOG_FORCE=1 core/tools/dev/vwheel.py --ff F --press "28:coin,30:start,52-120:gas,68-71:steer=-0.5" -- build/cab603 --save S --frames 4800 --no-menu --size 960x540   # force feedback (TECHNICAL 9c4, 9c5; Scud: game = scudplus in S); the SDL variable: a window without focus gets no joystick events: F logs SDL's uploads; coin / start / accel bound to the wheel too (jbutton11, jbutton9, jaxis2~-): a --press script resets the analog inputs every frame
build/cab603_headless --logo out/logo.png --save out/s --no-sound --out out/lg
build/cab603_headless --arcade-pieces out/arc --gpu 1920x1080 --no-sound   # the arcade look's font.png + title.scene (as PREPARE makes them, ~17 s) and title.png drawn from it (M3_LOG_TITLE=1: the frame; M3_TITLE_FRAME=N: another frame, to choose one; --data data/scudplus: Scud's)
build/cab603_headless --data data/scudplus --logo out/scud_logo.png --save out/scs --no-sound --out out/lg   # Scud's (tile layers, frame 4300)
mkdir -p out/cp && build/cab603_headless --course-pictures out/cp      # Scud's five course photos + lit cards (course<N>.png, _card; 8 s)
```
Two linked windows (TECHNICAL 13; separate `--save` dirs, each with the SINGLE EEPROM;
`--press-menu` = `--press` with the menus kept; the joiner picks the host heard;
one Down is Link play: since 2026-12-16 the Game row is the Play row itself):
```
M3_UI_SCRIPT="2:Return,3:Down,3.5:Return,4.5:Return,9:Return" build/cab603 --save out/lh ... --press-menu "$P" &
M3_UI_SCRIPT="2:Return,3:Down,3.5:Return,6:Down,6.5:Return" build/cab603 --save out/lj ... --press-menu "$P"
```
The window keeps each game's EEPROM in `<save>/<set>/` (a flat `<save>/eeprom.bin`
is copied into `dayto2pe/` once); the last game played is `game` in settings.ini,
so a script's main menu may open on Scud (the rows are the same: Play, Game, Link play;
Game is the row under Play when both games are made). `--frames` turns the menus off: linked window tests
leave it out and shoot with `M3_UI_SHOTS`. Scud SINGLE: put `ref/nv-ours/scudplus-single.bin` in `<save>/scudplus/eeprom.bin`.

After `Canvas::set_logo` / `set_pictures`, call `layout()` (the atlas is packed again; the scale is kept).
The window is the core's `app::run` (`core/src/core/app/run.cpp`) around Cab603's `cab::Module`
(`src/games/cab_module.*`, `cab_race.cpp`, `cab_link.cpp`; the hooks in `core/src/core/app/game_module.h`, by the
thread that calls them; `app::Shell` is what the shell lends them). Something new for Daytona or Scud goes in the
module, not run.cpp; a hook the shell lacks: add it to `GameModule` (per frame, never per polygon).
Main menu: logo top right, list from y 180 (9 rows fit at 16:9, ~2 more would). Pages
opened from it show tabs (L1 / R1, Q / E): a new page goes in `FrontEnd::pages`.

The arcade look's pieces (`data/<set>/font.png`, `title.scene`; their frames, font place and crop: the game's `ui::ArcadeLook`, `arcade_look.h`, Cab603's `cab::register_arcade_looks`) are made by the logo's job;
`Canvas::game_text(GAME_ROW, ...)` draws the game's font (Outfit until it is made); the title
picture is drawn by `title_refresh` (`core/src/core/app/run.cpp`) on a menu when the size changes. The pause and
main menus and their pages are drawn in that look (`draw_arcade_menu`, `draw_game_rows`,
`FrontEnd::arcade_menu`; TECHNICAL 10c) when the font is there; PREPARE and the first start's ROMs (`alone_page`) always, Outfit
standing in until the font is made; `draw_ask` as `draw_game_ask` (`M3_UI_ASK=1`: the Courses
pop-up even with Scud's packs made); lay it out in the font's cells (`game_k`), not `s()`: the font's sizes are whole
multiples. Glyphs the font lacks: our own row in `game_font.cpp` (`OWN`, codes 0x80 on).
`M3_UI_SCRIPT="2:Return,3:Return,12:Escape,13.5:Down,15:Return" M3_UI_SHOTS="13,17"` (pause, then Settings).
A paused race: `"2:Return,3:Return,25.6:5,27.4:1,29.1-30.1:1,41.3-42.3:1,53.4-62:Up,62:Escape"` (shots ~63).
The pause greys the race (`UiFrame::game_desat`, read by layer.frag / model.frag `opt.x`); a list
cut to its panel: `Canvas::clip_y` ... `clip_off()` (CPU-side, any quad). Panels: `game_panel`, black 0.88 over a race (`panel_black`), 0.72 else.
A logo just made and shown plays `ui::play_pop` (made in code, its own SDL stream; TECHNICAL 10c "The logo's pop").
A logo made a new way: raise `ui::logo_version(set)` (`logo.h`); the window remakes
older ones (`data/<set>/logo.version`). Menu colours: `ACCENTS` (frontend.cpp) and the banners in `ui.frag`.

The first start: the ROMs screen stays (Outfit) while the zips are unpacked and until the starting game's font is made (a "making the menus" row with its %, `RomsView::making`; `Preparer::take_pieces`, ~frame 2000 of its logo run; `Preparer::first` runs first, the other jobs `wait_first`), then PREPARE in the game's font. Shots in that loop: `M3_UI_SHOTS_PREPARE`, not `M3_UI_SHOTS`.
PREPARE ("Preparing your games", `core/src/core/ui/prepare.*`; the logos are the core's, the rest Cab603's registered `ui::PrepareJob` / `PrepareGroup` in `src/games/cab_prepare.*`) opens at start-up when a logo, the
dome or (Courses on) a Scud pack is missing, and takes the first key of a script
(Return = Continue in the background): with a fresh scratch folder add a key first.

Our course select over Daytona's (`cab::CourseSelect`, `src/games/scud/course_select.*`, a `ui::GameScreen` the menus show: `FrontEnd::show_screen`) draws at the game's 496x384 pixels:
`Canvas::game_area` with `game_image` / `game_image_part` / `game_rect` / `game_text_at` (nearest);
the wheel (and a pad's left stick bound to the steering: `Controls::steer_on_left_stick`, no menu
stepping then) lights a course by its place, Daytona's edges (`CourseSelect::course_wheel`; centre = BD, where the
screen opens; SB left; test it with `vwheel.py` and a save whose
`pad_steer_left/right` are `jaxis0-/+@Cab603 virtual wheel`; vwheel's clock runs ~1 s ahead of the window's).

The quick way to a select (the maintainer's tip, 2026-12-15): coin at frame 300 (the attract has begun
at 265) and START: the course select is up at 325 instead of 1325; the older commands' frames above
(coin 1300) can all be 1000 sooner.

Scripted inputs (`--press`, `core/src/core/tools/press.h`): `F-U:NAME`, names coin start
test service view1..4 gear1..4 left right gas brake aN=HEX iN=HEX.

`--env NAME=VALUE` sets a debug switch from the command line (the Android app's
launch has no environment: `--es args "'--env M3_SOUND_INLINE=1 ...'"`).
`M3_LOG_BEACON=1`: link play's beacon packets and the port's bind.
`M3_LINK_VERSION=X`: claim Cab603 version X in the link's hello and beacon (a mismatch test; TECHNICAL 13).
`M3_PICTURE_MS=N`: at most one picture every N ms (a test of the picture thread's load).
`M3_SCENE_INLINE=1`: the 3D scene built on the game thread (the old way; TECHNICAL 5a "The scene thread").
After the pick ours stays over Daytona's "course decided" (`select_over` = mode `SCREEN`: a game's `ui::GameScreen` over its running board); the photo is put in the
below layer (`cab::Module::below`, `course_photo`; `src/games/cab_race.cpp`), Scud's map in our texture-sheet copy and the car select's badge (`course_map`).
The announcer's course call (PE's `A0 14 3B/3C/3D` at the decision) is swapped to the Scud course's kind by
`D2Board::course_call` (set by the hook; TECHNICAL 15 "The announcer calls the Scud course"). A board restart
clears the DSB2's swaps and `course_call`. `--drive` stays off while the hook asks or passes the select.

Settings: a core line (display, sound, input) goes in `ui::Settings` (`settings.*`); a
Cab603 line (the games' options, link play, the arcade's settings) in `cab::Options`
(`src/games/cab_settings.*`); keys, defaults and clamps in its `load_line` / `save_lines`.
A row showing a game's option: `cab::Rows` (`src/games/cab_rows.*`, the core's `ui::GameRows`, `FrontEnd::rows`):
its `rows(Slot)` for Settings' Display / Sound places and the Game options page, `value_text` / `toggle` /
`activate`, and the main menu's Game entries (`choices` / `chosen` / `choose`); the main menu's Link play
(`Slot::Main`), the Courses pop-up (`ask_text` / `ask_accept`), the title's names (`names`) and the game's own
pages (`page` / `page_rows` / `page_back` / `edit_text`; Link play and the lobby: `src/games/cab_link_pages.cpp`,
`FrontEnd::show_page`, `page_on`, screens `GAME_PAGE + p`). What Cab603 asks of the shell is one
`ui::Request::Game` with the code in `cab::Asks` (`src/games/cab_asks.h`). A new Id in `FrontEnd`'s enum
must not share a name with the canvas's fonts (`GAME_ROW`, `TITLE`, ...): it hides them in `frontend.cpp`.
