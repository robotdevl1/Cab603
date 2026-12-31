# 8a. Menus and settings

## What you will learn

- How the window wraps the arcade board: three modes (menu, game,
  paused), with the board running its attract unseen behind the menus.
- Why one button, Start, means three things, and how the board's own
  game mode decides which.
- The menus' structure: screens of rows, pages with tabs, a stack to go
  back through, and `settings.ini` written back whole.
- The menu's music: a second sound board of our own playing the game's
  tunes.
- How to drive the menus by script and take their pictures.

It builds on [1b](../1-use/1b-import-and-play.md) (the first start) and
[7a](../7-controls/7a-inputs.md) (the controls). The menus' arcade look
is [8b](8b-arcade-look.md); the settings kept in the game's own EEPROM
are [8c](8c-eeprom.md).

## How it behaves

An arcade cabinet has no menu: power on, attract, coin, race. Ours adds
one around the board, and keeps the board as it is inside it.

- **MENU**: the title screen and the menus. The board boots and runs its
  attract behind them, nobody at the cabinet: its sound is dropped and its
  frames are not shown. While the menu is up we play music of our own
  (below).
- **GAME**: the board shown, the player's controls reaching it.
- **PAUSED**: the game thread idles; the last frame stays under the pause
  menu ([8b](8b-arcade-look.md) greys it).

PLAY and RESUME go to GAME. **MAIN MENU** from the pause asks the game
thread to save the EEPROM and backup RAM and power the board on again;
the recompiler keeps its compiled blocks
([4b](../4-recompiler/4b-threads-memory-kept.md)), so the second boot is
quick.

**Start means three things.** A pad has one Start button and the cabinet
needs it for START, but the pause menu needs a button too. The window
reads the game's own state, a byte of the board's RAM it writes every
frame (the game mode):

| Where the game is | The pad's Start |
|---|---|
| a race (PE and Battle on the Edge: game mode `0x0e`-`0x11`; Scud: `0x13`-`0x15`) | opens the pause menu at once |
| a select screen (PE: `0x0d`; Scud: `0x11`) | the cabinet's START, held as long as the button is (PE's TIME ATTACK: "hold the start button and decide with the accelerator") |
| anywhere else | a tap is START; held 0.5 s, the pause menu |

Esc on a keyboard always pauses. The Special action of the special cars
moved to the pad's X, so Start is free in a race.

## How we found it out

The game-mode byte came from sampling the RAM in headless runs: one byte
that steps through the attract, START, the selects, loading, the countdown
and the race, the same address in PE and Battle on the Edge, another in
Scud (a fresh EEPROM: 5 the attract, 0x11 START and the selects, 0x12
loading, 0x13 the countdown, 0x15 racing). Its map entries are in
`tools/dev/program_map.csv` (`grep game_mode`).

The rest is ours to decide, and much of it was decided by the maintainer
playing on the 780M PC: the logo top right with the list on the left so
nine rows fit at 4:3 and 16:9, page tabs on the shoulder buttons, the
music, the colours, free play by default.

## Our design and code

The front end began in Reel603 (ours): `core/src/core/ui/canvas.*` (text,
panels, images in one atlas; a `UiFrame` the renderer draws over the
game), `frontend.*` (screens, rows, keyboard, pad and mouse),
`settings.*`, `bindings.*`. The modes and the board's threads are in
`core/src/core/app/run.cpp`. The settings file's lines are split: the core's
`ui::Settings` holds display, sound and input; a game adds its own through
`ui::GameLines`, and Cab603's (the dome, Scud's courses, the light toggles,
link play, the arcade's own settings) are `cab::Options` in
`src/games/cab_settings.*`. The rows that show those options come from the
game too: the core's lists hold places (`SLOT` rows) that a
`ui::GameRows` fills, and the front end asks it for their values and what
a press does. Cab603's is `cab::Rows` in `src/games/cab_rows.*`: Settings'
Full sunlight, Window glare, Car shadow, Reflections, Wet road, Headlights, Baked light, Flame light, Menu music and Sound test, both games' Game
options pages, and the entries of the main menu's Game.

- **Screens and rows.** `FrontEnd` has a screen (`TITLE`, `MAIN`,
  `SETTINGS`, `CONTROLS`, `ARCADE` for Game options, `LINK`, `LOBBY`,
  `ROMS`, `PREPARE`, `PAUSE`, ...) and a stack of the ones under it.
  `items_for(screen)` gives a screen's rows, each one kind: a button, a
  toggle, a slider, a choice, a section heading, a binding, a note, a
  status, a text box. Drawing, mouse targets and the preview of a page
  beside its row all come from that one list.
- **Requests, not actions.** The front end does not start boards; it
  returns a `Request` (`Play`, `Resume`, `QuitToMenu`, `SettingsChanged`,
  `GameChanged`, ...) and `app::run` acts on it (a `Game` request: the game's `GameModule::request`). A setting changed on the
  main menu restarts the board behind the menu when the page is left;
  from the pause menu, a game setting waits for MAIN MENU.
- **The program's name is the game's.** The front end names no program:
  the title's lines, the menus' bar caption and the credits' first lines
  come from the game (`ui::ProgramText`, `GameModule::program_text`,
  handed to `FrontEnd::init`); the core adds only its own thanks after them.
- **Page tabs.** A page opened from the main menu (Link play, Settings,
  Game options, Controls, ROMs, Credits) or the pause menu shows its
  menu's pages as tabs; L1 / R1, Q / E or PgUp / PgDn step through them
  (`FrontEnd::pages`, `step_page`). Back returns to the menu on the row of
  the page last shown.
- **Back, all the way out.** Back on the main menu goes to the title; Back
  there asks "Quit?", with Cancel chosen first. Quit in the menu asks
  nothing.
- **Settings' sections.** Graphics, Light and shadow, Display, CRT screen
  and Sound (`settings_items` in `frontend.cpp`; the game's own picture
  rows go under Light and shadow). HDR white shows with HDR on, and the CRT look's
  own rows with a look on.
- **Quality.** The first row of Settings sets every row that costs the
  graphics card at once: Lowest, Low, Medium (the PC's defaults), High or
  Highest (`Settings::QUALITIES`; the game's own rows by
  `GameRows::set_quality`). The level is not saved: it is read back from
  the rows, and reads Custom when they fit none.
- **Reset to defaults**, the last row before Back, asks first (the
  pop-up of the title's Quit?, starting on Cancel), then gives the page's
  rows a new player's values: `Settings::reset`, and
  `GameRows::reset_settings` for the game's own. What is not on the page
  stays: the controls, the game options, linked play, the game played.
- **The Play row.** With more than one game made, Play is one row whose
  value is the game: left and right pick Daytona USA 2, Scud Race Plus or
  Daytona USA 2 + Scud (Scud's courses in Daytona's engine, chapter
  [12d](../12-scud/12d-course-select.md)); Enter plays it. Between Daytona
  and + Scud the board is the same and nothing restarts; to or from Scud
  Race Plus the board changes.
- **Saves per game**: `<save>/<set>/eeprom.bin` and `backup.bin`; the
  last game played is `game =` in `settings.ini`, and the window starts it.
- **`settings.ini`** is read at start and written back in full with a
  comment on each line, so it always lists every setting and binding.
  Display (fullscreen, widescreen, picture width, lighting, textures,
  anti-aliasing, resolution, bloom ...), sound (volume, music, effects,
  voices, engine,
  menu music), menu colour, the controls, and the Game options of each
  game.
- **Volumes**: Volume is the SDL stream's gain up to 100; from there to
  200 our own limiter makes the sound louder and eases loud peaks down, 2 ms
  ahead of them, instead of clipping them. Music scales the DSB2's
  output ([6a](../6-sound/6a-sound.md)); Effects scales the sound board's
  samples before the DSB2 adds its music; Engine is the player's own
  engine's share of those ([6a](../6-sound/6a-sound.md)). Voices is Daytona 2's
  pit crew, quiet in the game's own mix: 25 is the game's level, 50 twice
  that. Defaults: music and effects 100, voices and engine 50.
- **The menu's music.** A second `Dsb2` of our own (16 MB), run on the
  game thread while the mode is MENU (the 68000 core is shared, its context
  swapped), keeps the sound queue topped up to 0.15 s. Settings > Menu
  music picks a tune: first those the game was never heard playing (1-4,
  12, 13, 14, 18; 18 is the default, the maintainer's choice), then the
  game's own. The first tune boots the DSB2's program, music a second
  later; a change goes to the running program in about 0.25 s; a tune that
  ends is asked for again. Silent in the pause menu.
- **The sound test** (Settings > Sound test): a number for the music, a
  number for the effects, a press to play, as the 16-bit games had. No list of
  effects was needed from the program: a command is `A0`, a bank and a number,
  so the headless tool played every one on a sound board alone and kept those
  that made a sound (`M3_SOUND_SCAN`): 608 in Daytona 2, 157 in Scud Race
  Plus. A race uses only some of the banks
  (`src/games/cab_sound_test.cpp`).
- **Rebinding** (Controls): a key by its SDL name; a pad's buttons,
  sticks and triggers pushed far; a wheel's axes and buttons by how far
  they moved from where they rested ([7a](../7-controls/7a-inputs.md)).
- **Test switches**: `M3_UI_SCRIPT="T:Key,..."` pushes key events (SDL
  names) at seconds after start; `M3_UI_SHOTS="T,..."` saves the window's
  picture then, menus included, as `ui_TTT.T.png` in `--shot-dir`.
  `--frames`, `--press` or `--no-menu` skip the menus (straight to GAME).
- **Front ends**: `--game SET` picks the game for one run; with `--no-menu`
  it starts at once and Esc quits. Started from another folder, the program
  works in its own when the made games are there.

## Try it

In chapter 1b's folder `try`, with the save folder `s` of chapter 3a. Use a
new save folder `m`, so the window starts as a player's would:

```sh
mkdir -p m mshots && cp s/eeprom.bin m/
M3_UI_SCRIPT="3:Return,4:Down,4.5:Down,5:Return,6.5:E,8:Escape,9:Up,9.5:Up,10:Return" \
M3_UI_SHOTS="2.5,3.8,4.8,6,7.5,9.8,13" \
timeout 40 ../build/cab603 --save m --size 960x540 --unthrottled --shot-dir mshots
```

On our laptop (with the dome not yet made for this folder) the pictures
were:

| Shot | What |
|---|---|
| `ui_002.5.png` | PREPARING: the dome's job; Return at 3 s sends it to the background |
| `ui_003.8.png` | the title |
| `ui_004.8.png` | MAIN MENU, Link play chosen, its text in the right panel |
| `ui_006.0.png` | LINK PLAY: this PC's version, HOST A RACE, an address box |
| `ui_007.5.png` | SETTINGS, reached by E (the next tab) |
| `ui_009.8.png` | MAIN MENU again, Play chosen: `◀ DAYTONA USA 2 ▶` and its text |
| `ui_013.0.png` | the game's attract: PRESS START BUTTON, FREE PLAY |

With nothing to prepare the title comes first, and the first Return opens
the main menu one step earlier: move the later times to match. The run
ends at 40 s (`timeout`). Then:

```sh
grep -E '^(game|coin_setting|menu_colours|menu_music) ' m/settings.ini
```

```text
game = dayto2pe
menu_colours = 2
menu_music = 18
coin_setting = 27
```

`coin_setting = 27` is free play, set the first time and written into the
EEPROM ([8c](8c-eeprom.md)'s `ee.py` on `m/dayto2pe/eeprom.bin` says
`coin 27`).

**The menu's music.** Record what goes to the sound device for 12 seconds
and measure it in half seconds:

```sh
M3_AUDIO_WAV=menu.wav timeout -s INT 12 ../build/cab603 --save m --size 960x540
python3 -c "
import wave, numpy as np
w = wave.open('menu.wav'); r = w.getframerate()
a = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16)
print([int(np.abs(a[int(s * r) * 2:int((s + .5) * r) * 2]).mean()) for s in np.arange(0, 6, 0.5)])"
```

```text
[0, 0, 261, 1131, 900, 489, 597, 1221, 940, 638, 977, 1058]
```

Silent for the first second while the DSB2's program boots, then the tune.
(`timeout -s INT` lets the window close the file; a plain kill leaves it
with no length.)

## What went wrong

!!! example "Logos that never came"
    On the 780M PC the menus had no logo. The logo was made by the game's
    own board when its attract reached the title frame, about 76 s after
    power on, but only if PLAY had not been pressed first; a player who went
    straight in never got one. The logo is now made by a board of its own on
    a background thread, whatever the player does
    ([8b](8b-arcade-look.md)).

!!! example "Credits and Quit off the screen"
    The logo above the list pushed the last rows off a 16:9 window. The
    logo moved to the top right and the list to the left from y 180 (of
    1080): nine rows, their hint and the key hints fit at 16:9 and 4:3.

!!! note "Not checked"
    Everything here was driven by keys in scripts, and the Play row by a
    pad mapped from `vwheel.py`. Not checked in a script: the mouse, the
    lobby opened from Link play.

## Where the detail is

TECHNICAL.md 10 "The front end" (modes, layout, page tabs, saves per
game, the menu's music, volumes, menu colour), 10c "The Play row" and
"Daytona USA 2 + Scud on the Game row"; 9 "The pad's Start held on the
selects".
