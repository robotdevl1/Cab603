# Cab603

A native PC port of the arcade game **Daytona USA 2: Power Edition** (Sega
Model 3, 1998), in progress. Unofficial: not affiliated with or endorsed by
SEGA (see the end of this page). The game's PowerPC program is recompiled to
native code, and it runs inside our own model of the Model 3 board. The 3D is
drawn by a modern Vulkan renderer at any resolution, in true widescreen. SDL3
handles the window, sound and controls.

Scud Race Plus on the same core: started (it boots and races, with its
music). With its ROMs made, the main menu's **Game** row switches between
Daytona USA 2 and Scud Race Plus (the board starts the other game behind the
menu); each game keeps its own saves (`save/dayto2pe/`, `save/scudplus/`).
If play slows down (pictures or the game falling behind for some seconds),
the program writes a line about it to `save/slow.log`: send that file with a
report. **F10** while it is slow saves the program's state to a new folder
`save/dumps/<date-time>/` (the window's title says which for a few seconds;
keep playing about 5 s after the key for the game's part): send the whole
folder. It holds the last ten minutes' timings and memory use a second at a time, each
thread's CPU use, the machine's clocks and temperatures, a picture, your
settings and the game's working memory (`ram.bin`: made from your ROMs, so
keep it private, for the developer only).
Scud's Game options has its own operator settings: game mode, each course's
laps (outside Japan, as on the cabinet), difficulty, free play, attract sound
and Region (Japan; USA, where it is *Sega Super GT*; Export). At Scud's course select the wheel's position picks the course (as
on the cabinet: centre BEGINNER DAY, left SUPER BEGINNER, further right
harder ones); hold it there and press the accelerator. The full list is in `PROGRESS.md`.

**This project contains no part of any game.** You need your own copy of the
arcade ROMs: MAME's `dayto2pe` set, plus `daytona2` for the dome (and
`scudplus` + `scud` for Scud Race Plus). The program reads them on your
machine and makes everything it needs from them there, including the
translated program code. Do not share the ROMs or the files made from them.

> **Status: early.** The ROM tool is done; our model of the board runs the
> game in a window with our Vulkan renderer (its attract and a race draw as
> in MAME), with the sound board and the DSB2 music board (the effects
> mixed 4:1 louder against the music than MAME mixes them, as Supermodel
> does: at MAME's balance the music drowned them). The game's
> PowerPC code is now recompiled to native code while it runs (on your
> machine, kept in `cache/` for the next time): headless, an old laptop
> runs a race at about three times real speed. It opens on a menu (the
> board boots behind it) with the game's logo, drawn from your ROM the first time
> (on the **Preparing your games** screen; the name in type until then); Esc pauses. Inside Settings, Game options, Controls and the
> other pages, L1 / R1 (or Q / E, PgUp / PgDn) step between the menu's pages. The menu plays a tune from the game's own music board (Settings > Menu
> music; for Daytona 2 the first ones are those the game itself never plays, for Scud Race Plus its nine). The menu's colour (Settings > Menu colour) is red, yellow or blue, the colours of Daytona 2's logo; red unless you choose another. Widescreen fills any screen from 4:3 to 32:9 (or up to 16:9 / 21:9 with bars) with
> the race HUD moved out to the sides (in both games) and Daytona 2's car and transmission selects spread across it. Smooth motion (Settings, on by default) draws the 3D at
> your screen's refresh rate, moved between the arcade's 57.5 pictures a second; Enhanced lighting
> lights every pixel and adds the Real3D's own shine on cars and glass, and Smooth textures take
> the shimmer out of distant crowds, fences and road (Sharp: also close textures upscaled,
> crisper lettering and outlines for more GPU; Arcade: both as MAME); anti-aliasing (MSAA,
> 4x by default) smooths the 3D's edges. The Real3D's spotlight is drawn (a wall scrape's sparks light the wall and road round them, as Supermodel shows). Car shadow (Settings, on by default): your car gets the shadow the arcade draws under the other cars (it draws none under yours). The other cars' windows are glass with the sky's reflection as your car's are (the arcade gives them plain tinted windows). Baked light (Settings, on by default): on Scud Race's courses the cars and the scenery darken in the mansion hall, the temple, tunnels and under bridges, and buildings shade what is under them, from light worked out on your machine when each course's scenery is made (the arcade keeps everything equally lit; SUPER BEGINNER, a room, is left as it is). Flame light (Settings, on by default): on Scud Race's MEDIUM course the torches and braziers light the cars and walls near them, flickering. Bloom (Settings, on by default): a soft glow round the brightest things (lamps, torches, lit signs, the sun's glints on the cars), strongest at night and indoors; it costs some GPU time (about 4 ms a picture at 1080p on a laptop's Intel HD 620, much less on a recent graphics card). Game options set the arcade's own settings (race
> type, laps, difficulty, free play, region, announcer: Mitsuyoshi or Dennis in any region). Controls: keyboard, pads and wheels, the
> 4-speed lever and the four views, changed in the menu (a wheel: its own
> dead zone and how far it turns for full lock, under Controls). **Force
> feedback** from the cabinet's own drive board program (each game's own), run on your machine:
> a wheel is centred, pulled in the turns, shaken on the kerbs and kicked in
> crashes; gamepads rumble on the kerbs and in crashes (Controls > Force
> feedback: strength, 70 % by default, or off; gamepad rumble; reverse the
> wheel's force if it pushes the wrong way). Not yet tried on a real wheel (the maintainer has none; tested with a virtual one): reports from wheel owners welcome. A pad's Start tapped is the cabinet's START, held it opens the pause menu; in a Daytona 2 race (Power Edition or Battle on the Edge) a press opens the pause menu at once; on the game's select screens where it is the cabinet's START held for as long as you hold it (Daytona 2's own TIME ATTACK: hold Start on the AT/MT select and press the accelerator). A pad's X (the **Special** control; no key until you set one, START's key does the same) is the cabinet's START held in a race: with one of SUPER BEGINNER's special cars it acts as in Scud (below). With `daytona2.zip` too, BEGINNER
> can be raced in **Battle on the Edge's indoor dome** (Game options > Beginner course: The
> dome): the program runs Battle on the Edge once on your machine (about a minute, on the
> Preparing screen, kept in `cache/`) and draws its scenery round Power Edition's race. Hold **VIEW** on
> the course select as BEGINNER is chosen to race it in the other scenery for that game: the red
> corners round BEGINNER turn blue while VIEW is held. With Scud Race Plus's ROMs too,
> Game options > **Courses: Scud Race** races **Scud Race's five courses in Daytona 2**: at
> the course select our own screen shows Scud's course pictures (20 s to choose), and the
> course is raced in BEGINNER's place among Scud's scenery, with Scud's own course map in
> the HUD (pictures and scenery made from your ROMs once: the first time you choose Scud Race
> there a box asks first, OK making all five courses on the Preparing screen, a few minutes; **hold START while you pick** (a pad's Start + A, the START key + Enter or the accelerator; START alone never picks) for Scud's **mirror course**: the cards' maps flip while START is held, and the race is the same course with the picture flipped left to right and the steering turned round to match; a course
> whose scenery is not made yet, when you went on meanwhile, waits on a progress bar after you pick it; not
> in linked play; lit as Scud's board lights it (brighter than a Daytona board: the night course's blue sky and lit roads, as Supermodel draws them); MEDIUM's bridge driven over and under and its stone head in the START arch; Scud's yachts, palms, planes, torches and toys too, as Scud's own race left them; SUPER BEGINNER's windows show Scud's cloudy sky, turning with your heading; on SUPER BEGINNER the **bowling pins are played**: knock them down with your car, a ball a lap, scored as ten-pin bowling (pin map and score at the left), and the other cars are Scud's toys (tanks, buses, rocket cars and the rest, each car the toy it is in Scud); **hold START on Daytona's car select** (a pad's Start, or the START key) when the car is picked (the accelerator, or the time running out) and you drive one of Scud's **special cars** yourself: EASY the bus, NORMAL the tank, HARD the cat, SPECIAL the rocket car, with the chase cameras placed as Scud places them (high behind the bus, close behind the cat); in the views from the driver's seat the toy is not drawn; Daytona's car handles as before; in the race START (a pad's X, Special) does what it does in Scud: the **rocket** boosts with its flame lit (three boosts a race, about three seconds each), the **tank** fires its gold shell that flips a car it hits (Scud's counters at the bottom count the rocket cars, tanks and buses you hit), the **bus** sounds its horn and the **cat** meows (again each second while held); **Scud's pit lanes work** (BEGINNER DAY, BEGINNER NIGHT, MEDIUM, EXPERT; SUPER BEGINNER has none, as in Scud): drive over the line across the lane's mouth and Daytona's own pit takes over: PIT IN, your box, PIT WORK, then about three seconds of AUTO DRIVE up the lane to ~156 km/h before the car is yours again (keep the gas down for a smooth take-over); each course with its own Scud race tune and Scud's own time: its start time and its checkpoints round the lap, each adding Scud's time for your difficulty setting; **Scud's laps** (SUPER BEGINNER 6, BEGINNER DAY and NIGHT 4, MEDIUM and EXPERT 3, or what you set in Scud Race's Game options) and **Scud's starts**: MEDIUM and EXPERT from a standing grid with a count, the others rolling, or all rolling with Game options > **Scud start: Rolling**; scenery made again once after this update; again for the special cars and once more for the rocket's flame and the shell). **Link play** (main menu) races other PCs on
> your network, a cabinet each, as the arcade's linked cabinets (Daytona USA 2 or Scud Race Plus; every PC on the same game and the same version): one PC hosts (its Game options are
> everyone's), the others pick its race from the list (or type its address), and the host starts
> it; the race goes on under the pause menu; TCP port 9178 and UDP 9179 (the hosts' beacon) must be
> open. Tried so far on one PC with two windows, not yet on two PCs. `PROGRESS.md` has the plan.

## Building (developers, Linux)

Needs CMake, Ninja, a C++20 compiler, Python 3 and git (the build fetches
the Musashi 68000 core and the MIR compiler). With your zips in `roms/`:

```
./build.sh
build/cab603 --save save      # the game, fullscreen at first (keys: build/cab603 --help; --size 1280x720 for a window)
```

Also needs SDL3, the Vulkan loader and headers, and `glslc` (shaderc).

## A build to copy to another Linux machine

```
tools/build_ubuntu24.sh      # needs Docker or Podman
```

builds inside an Ubuntu 24.04 container and packages `dist/Cab603/`
(and `dist/Cab603.tar.gz`): the program (SDL3 and the C++ runtime
inside), a start script and an empty `roms/`. It holds no part of any game
(the script checks): the player's zips go in `roms/` or are given on the
ROMs screen. It runs on any Linux with glibc 2.39 or newer and a Vulkan
driver (Bazzite, SteamOS, Fedora, Ubuntu 24.04). Unpack it anywhere and run
`./cab603.sh` (fullscreen; `--size 1280x720` for a window; `--mame-tint`
tints textures by MAME's rule instead of Supermodel's), or add that
script to Steam. `PLAY.txt` inside has the keys. `--with-data` also puts in
this machine's data made from the ROMs and the recompiler's cache (a
package for your own machines only).

## A Windows build

```
tools/build_windows.sh [--package]   # needs MinGW-w64 (Arch: mingw-w64-gcc)
tools/dev/win_check.sh               # under Wine, against the Linux build
```

cross-compiles `build-win/cab603.exe` here (SDL3 and the C++ runtime inside,
no Vulkan SDK needed); `--package` makes `dist/Cab603-win64.zip`
(`Cab603.exe`, an empty `roms/`, `PLAY.txt`), checked free of game data.
Needs Windows 10/11 64-bit and a Vulkan 1.3 driver; unpack it into a
folder you can write to. Built and tried under Wine (the same races,
pictures and saves as the Linux build, byte for byte; linked play between
a Linux and a Windows program); not yet tried on a real Windows PC.

## Your ROMs

The program makes what it needs from your zips (MAME's sets) itself, once,
on your machine: started with no game made, it shows its **ROMs** screen,
looks in `roms/` next to it, and takes zips chosen with **Choose zips…** or
dropped on the window (any file names: the chips are found by their
checksums). `dayto2pe.zip` is the game; `daytona2.zip` adds Battle on the
Edge's dome; `scudplus.zip` with `scud.zip` adds Scud Race Plus. More can
be added later from the main menu's **ROMs**.

Right after the import, the **Preparing your games** screen makes, in one go,
what the program draws from your ROMs: each game's logo and Battle on the
Edge's dome (a minute or two; more cores, quicker). **Continue in the
background** goes on to the game while they finish (the main menu counts
them down). Scud Race's logo made by an older version is made again once
(the letters are now cut whole). Scud Race's five courses (for Game options > Courses: Scud Race)
are made only when you first choose that option: a box says what will be
made (a few minutes, ~150 MB in `cache/`), OK makes them, Cancel leaves the
option off. The screen comes back by itself if something is missing at a
start (a new version that remakes the scenery, a deleted file).

Developers can also:

```
build/cab603_headless --import data roms         # the zips in roms/ into data/
python3 tools/romtool.py --list roms/*.zip   # the same in Python: which games your zips make
python3 tools/romtool.py roms/*.zip          # and unpack them into data/
```

## Credits and licences

This project's own code is under the MIT licence (`LICENSE`). Third-party
code and the references used are listed in `THIRD_PARTY.md`.

A clean-room project: the board is written from how the hardware behaves,
with MAME (BSD-3-Clause; the parts adapted are credited) and Supermodel
(GPL-3; read and run for comparison only, never copied) as references, and
the game's program is studied with our own tools. No code, tools or
technical documents from other ports or recompilations are used.

Daytona USA and Scud Race are trademarks and copyright of SEGA. This is an
unofficial fan project; it is not affiliated with or endorsed by SEGA.
