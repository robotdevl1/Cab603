<!-- Pictures and clips live on the `media` branch, so main holds no part of any game -->
<div align="center">

# Cab603

### Sega Model 3 arcade racing, recompiled for the modern PC

**Daytona USA 2: Power Edition** and **Scud Race Plus**, running natively at any resolution,<br>
in true widescreen, through a modern Vulkan renderer.

[![Download](https://img.shields.io/github/downloads/robotdevl1/Cab603/total?style=for-the-badge&logo=github&label=downloads&color=e8352b)](https://github.com/robotdevl1/Cab603/releases/latest)
[![Guide](https://img.shields.io/badge/read-the%20guide-1d4f91?style=for-the-badge&logo=materialformkdocs&logoColor=white)](https://robotdevl1.github.io/Cab603/)
[![Ko-fi](https://img.shields.io/badge/support-Ko--fi-ff5e5b?style=for-the-badge&logo=kofi&logoColor=white)](https://ko-fi.com/robotdevl1)

![Linux](https://img.shields.io/badge/Linux-x64-333?logo=linux&logoColor=white)
![Windows](https://img.shields.io/badge/Windows-10%20%2F%2011-0078d4?logo=windows&logoColor=white)
![Android](https://img.shields.io/badge/Android-12%2B-3ddc84?logo=android&logoColor=white)
![Vulkan](https://img.shields.io/badge/Vulkan-1.1%2B-a41e22?logo=vulkan&logoColor=white)
![SDL3](https://img.shields.io/badge/SDL-3-1d4f91)
![License](https://img.shields.io/badge/license-MIT-3da639)

<img src="https://github.com/robotdevl1/Cab603/raw/media/hero-v030.gif" alt="Racing through a glass tunnel, a gilded hall, an airport at night, past waterfalls and down a red canyon in Cab603" width="820">

</div>

---

## Not an emulator

Cab603 **recompiles** the arcade game's PowerPC program into native code on
your machine, and runs it inside a model of the Model 3 board written from
scratch. The code is compiled while you play the first time and kept, so
later starts load it in about a second. The picture comes from a new Vulkan renderer, not a copy of the
Real3D chip. You get the arcade's own game logic, physics and sound, drawn
the way a PC game is drawn:

<p align="center">
<img src="https://github.com/robotdevl1/Cab603/raw/media/arcade-and-now.jpg" alt="The same moment in the arcade look, and at the highest settings" width="100%"><br>
<sub>The same moment of the same race: Cab603 set to the arcade's own 496x384 look, and with everything turned up.</sub>
</p>

<table>
<tr>
<td width="50%"><img src="https://github.com/robotdevl1/Cab603/raw/media/daytona-medium-canyon.gif" alt="Daytona USA 2, MEDIUM: the canyon"></td>
<td width="50%"><img src="https://github.com/robotdevl1/Cab603/raw/media/daytona-medium-moon.gif" alt="Daytona USA 2, MEDIUM: under the full moon"></td>
</tr>
<tr>
<td align="center"><sub><b>Daytona USA 2: Power Edition</b>, MEDIUM: the canyon and its derailed train</sub></td>
<td align="center"><sub>The same lap, a little earlier: under the full moon</sub></td>
</tr>
</table>

- 🖥️ **Any resolution, any shape.** From 4:3 up to 32:9, with the race HUD moved out to the edges.
- ✨ **Smooth motion** at your monitor's refresh rate, up to 8x MSAA, per-pixel lighting, and textures that no longer shimmer.
- 🌤️ **Live car shadows, ambient occlusion, bloom and HDR.** All optional; one **Quality** setting, Lowest to Highest, picks the picture for your machine.
- ☀️ **The arcade's sunlight**: roads, lines and walls as bright as on the cabinet, or held back for darker asphalt (Settings > Full sunlight).
- 🔍 **3D resolution** from 50% to 200%, its own setting: the HUD and menus stay sharp.
- 🪞 **Reflections**: the sky, the road and the walls in the cars' paint and windows (off by default).
- 🌧️ **Wet road**: the track after the rain mirrors the cars, the walls and the sky (off by default).
- 🔦 **Headlights**: on Scud Race's courses the cars light their way through tunnels and the temple (off by default).
- 🎵 **Sound test**: every tune, effect and voice in your ROMs, one by one, as the 16-bit games had it (Settings > Sound test).
- 📣 **Voices**: the pit crew's countdown and calls, quiet in the arcade's mix, are twice as loud; a slider of their own turns them down or further up.
- 🔉 **Volume up to 200**, for quiet speakers: loud moments are held back, not distorted.
- 💨 **Motion blur**: the road and the scenery streak past; your car and the dials stay sharp (off by default).
- 📺 **A CRT look**: scanlines, Trinitron or JVC style, a curved screen, down to the arcade's 384 lines.
- 🔊 **The real sound hardware.** The sound board and the music board run as they do in the arcade.
- 🎮 **Pads, keyboard and wheels.** Force feedback comes from the cabinet's own drive board program, and gamepads rumble too.
- 🌐 **Linked play over your network.** Each PC is a cabinet, as in the arcade's linked setup. Every PC needs the same Cab603 version (Linux, Windows and Android builds of one release link together); the Link play screen shows yours and marks races it can't join.
- 🎨 **A proper front end**, with the game's logo drawn from your own ROM.

<p align="center">
<img src="https://github.com/robotdevl1/Cab603/raw/media/ultrawide-canyon.jpg" alt="32:9 super-ultrawide" width="100%"><br>
<sub>32:9 with no stretching: you simply see more of the world.</sub>
</p>

## New since the first release

<table>
<tr>
<td width="50%"><img src="https://github.com/robotdevl1/Cab603/raw/media/v040-wet-road.gif" alt="A night race on a wet road, the lights and the cars mirrored in it"></td>
<td width="50%"><img src="https://github.com/robotdevl1/Cab603/raw/media/v040-signs.gif" alt="A car knocks over four barriers in a row on the night course"></td>
</tr>
<tr>
<td align="center"><sub><b>Wet road</b>: the track after the rain mirrors the lights and the cars</sub></td>
<td align="center"><sub><b>Loose signs</b> on Scud Race's courses go flying when a car hits them</sub></td>
</tr>
<tr>
<td width="50%"><img src="https://github.com/robotdevl1/Cab603/raw/media/v030-crt.gif" alt="A race with the Trinitron look"></td>
<td width="50%"><img src="https://github.com/robotdevl1/Cab603/raw/media/v020-shadows.jpg" alt="The same moment before, and with live shadows"></td>
</tr>
<tr>
<td align="center"><sub><b>The CRT look</b>: here Trinitron, 240 lines, slightly curved</sub></td>
<td align="center"><sub><b>Live shadows</b>: every car casts its own shape on the road</sub></td>
</tr>
<tr>
<td width="50%"><img src="https://github.com/robotdevl1/Cab603/raw/media/v020-ao.jpg" alt="The same moment without and with ambient occlusion"></td>
<td width="50%"><img src="https://github.com/robotdevl1/Cab603/raw/media/v030-win.gif" alt="The replay after a win on one of Scud Race's courses"></td>
</tr>
<tr>
<td align="center"><sub><b>Ambient occlusion</b>: soft shade under the cars and in the corners</sub></td>
<td align="center"><sub><b>Win on a Scud course</b> and Daytona's replay and staff roll play there too</sub></td>
</tr>
</table>

Also new: menus in the arcade's own look, Settings in sections, Scud's
courses on Daytona's own course select, HDR, an engine volume of its own,
games started straight from Steam or LaunchBox, and an early Android app.
The [releases](https://github.com/robotdevl1/Cab603/releases) have the whole list.

## Two games, one cabinet

With Scud Race Plus's ROMs as well, the main menu's **Game** row switches
between the two games, and its third choice, **Daytona USA 2 + Scud**,
lets you drive **Scud Race's five courses in Daytona USA 2**, with Scud's scenery, lighting, music,
checkpoints, pit lanes and laps. They are picked on Daytona's own course
select, Scud's five cards in place of its four, each with its photo behind:
hold the wheel or stick at an angle as on Daytona's own and keep it there
while you press the accelerator (let go, and BEGINNER is lit again), or
Left / Right (a pad's D-pad) and Enter (A).

<table>
<tr>
<td width="50%"><img src="https://github.com/robotdevl1/Cab603/raw/media/scud-medium.gif" alt="Scud Race, MEDIUM"></td>
<td width="50%"><img src="https://github.com/robotdevl1/Cab603/raw/media/scud-expert-v030.gif" alt="Scud Race, EXPERT"></td>
</tr>
<tr>
<td align="center"><sub><b>MEDIUM</b>: the torches light the walls around them</sub></td>
<td align="center"><sub><b>EXPERT</b>: from the old town into the gilded hall</sub></td>
</tr>
</table>

<p align="center">
<img src="https://github.com/robotdevl1/Cab603/raw/media/scud-beginner-day.jpg" width="32%" alt="BEGINNER DAY's glass tunnel">
<img src="https://github.com/robotdevl1/Cab603/raw/media/scud-medium.jpg" width="32%" alt="MEDIUM's temple">
<img src="https://github.com/robotdevl1/Cab603/raw/media/scud-beginner-night-v030.gif" width="32%" alt="BEGINNER NIGHT's airport">
</p>

## The dome

<p align="center">
<img src="https://github.com/robotdevl1/Cab603/raw/media/dome-v030.gif" width="640" alt="The indoor dome"><br>
<sub>Waterfalls, a glass roof, and a track the Power Edition was never meant to race on.</sub>
</p>

*Daytona USA 2* fans will remember the indoor dome from *Battle on the Edge*.
It's in here. Finding your way there is up to you.

## Look closer

The arcade had its secrets, and so does Cab603. Not every car is on the car
select, not every course is where you left it, and some buttons do more
than they say. **Hold things down. Try things on the select screens.** Read
the menus. Nothing here tells you what you'll find.

---

## Get playing

**1. Download** the [latest release](https://github.com/robotdevl1/Cab603/releases/latest) for your system:

| | Package | Needs |
|---|---|---|
| 🐧 **Linux** | `Cab603-linux-x64.tar.gz` | glibc 2.39+ (Ubuntu 24.04, Fedora, Bazzite, SteamOS…), a Vulkan 1.1 driver |
| 🪟 **Windows** | `Cab603-windows-x64.zip` | Windows 10/11 64-bit, a Vulkan 1.1 driver |
| 🤖 **Android** (early) | `Cab603-android-arm64.apk` | Android 12+ on ARM64 with Vulkan 1.1, a game pad; a recent phone for full speed |

**2. Bring your own ROMs.** Cab603 contains **no part of any game**. You need your own MAME sets:

| Zip | What it gives you |
|---|---|
| `dayto2pe.zip` | **Daytona USA 2: Power Edition** (required) |
| `daytona2.zip` | *Battle on the Edge*: something extra for Power Edition |
| `scudplus.zip` + `scud.zip` | **Scud Race Plus**, and Scud's courses in Daytona |

**3. Run it.** Unpack the package anywhere, put your zips in `roms/` (or
drop them on the window), and start `cab603.sh` or `Cab603.exe`. If you
already keep them for an emulator, Cab603 finds them there too:
EmuDeck's or RetroDECK's `Emulation/roms/model3` (or `mame`, `arcade`) and
MAME's `roms` folder. On the first
start it makes everything it needs from your ROMs, on your machine, in a
minute or two. To play on a Steam Deck or in Big Picture, add `cab603.sh` to
Steam as a non-Steam game. On Android, install the APK, then pick your zips
from the ROMs screen's **Choose zips…** (step by step below).

<details>
<summary><b>Each game on its own in LaunchBox, Steam or another front end</b></summary>

Start Cab603 once by itself, so it makes the games from your zips. Then add
`Cab603.exe` (Linux: `cab603.sh`) once per game, with these parameters:

| Game | Parameters |
|---|---|
| Daytona USA 2 | `--game dayto2pe --no-menu` |
| Scud Race Plus | `--game scudplus --no-menu` |

The game starts without the main menu, and Esc quits back to the front end.
Leave out `--no-menu` to keep the menus. (Versions up to v0.1.17: `--data
data/dayto2pe` or `--data data/scudplus` in place of `--game ...`, started in
Cab603's own folder.)

</details>

<details>
<summary><b>Android, step by step</b></summary>

**Install the app**

1. On the phone, open the [latest release](https://github.com/robotdevl1/Cab603/releases/latest)
   in the browser and download `Cab603-android-arm64.apk`. Or download it on
   a computer and copy it to the phone's **Download** folder (USB cable, phone
   set to **File transfer**).
2. Open the APK from the browser's downloads or the **Files** app. Android
   asks you to allow installs from that app: **Settings**, turn on **Allow
   from this source**, go back, then **Install**. If Play Protect warns about
   an unknown app, choose **Install anyway**.
3. Later versions install the same way, over the old one: your saves and
   everything the app has made are kept. Uninstalling the app removes them.

**Give it your zips**

4. Put your zips on the phone: copy them into **Download** over USB, or keep
   them on a USB stick or a cloud drive the Files app can open.
5. Start Cab603. On the **ROMs** screen choose **Choose zips…** and pick them
   (press and hold one to pick several): `dayto2pe.zip`, and `daytona2.zip`,
   `scudplus.zip` and `scud.zip` if you have them. The app copies them in,
   makes its games, and then removes its copies. Your originals can be
   deleted afterwards: the app doesn't need them again.
6. The first start makes everything from your zips on the phone: a few
   minutes. Keep the app open until the title screen. Scud's courses in
   Daytona are made the first time you choose Daytona USA 2 + Scud.

**Play**

7. Connect a game pad (Bluetooth or USB-C) before starting; the menus also
   take touch. Start held opens the pause menu.
8. Linked play needs the phone and the other players on the same Wi-Fi, all on the same Cab603 version.
   Some privacy ROMs block a new app's network: allow Cab603 in the
   phone's firewall (App info > Mobile data / network).
9. Snapdragon (Adreno) and Mali phones: **Settings > Display > GPU driver**
   can use a Vulkan driver of your own in place of the phone's (on Adreno
   Mesa's Turnip or a newer Qualcomm one; on Mali, experimental, a PanVK
   build for the phone's own kernel driver; as a driver zip the Android
   emulators take; where you get it is your choice). Used from the next
   start; one that does not work goes back to System.

**For advanced users (adb, from a computer)**

```
adb install -r Cab603-android-arm64.apk          # install or update
# start the app once (it makes its folder), then:
adb push dayto2pe.zip daytona2.zip scudplus.zip scud.zip \
  /sdcard/Android/data/org.cab603.app/files/roms/
```
Then **Look in roms/ again** on the ROMs screen. Zips put in that folder
are kept. The app's log is `files/log.txt` in the same folder, and state dumps
(both sticks pressed in for a second) go to `files/save/dumps/`
(`adb pull /sdcard/Android/data/org.cab603.app/files/save/dumps`).

</details>

The menus wear the arcade's own look: the game's font and a title picture
drawn again from its attract at your window's size, both made from your
ROMs the first time the program starts (for Scud Race Plus too). On the
main menu, left and right on **Play** pick the game (Daytona USA 2, Scud
Race Plus, Daytona USA 2 + Scud) and Start plays it. Pausing a race greys
it behind the menu.

<table>
<tr>
<td width="50%"><img src="https://github.com/robotdevl1/Cab603/raw/media/title.jpg" alt="Daytona USA 2's title screen in Cab603"></td>
<td width="50%"><img src="https://github.com/robotdevl1/Cab603/raw/media/menu.jpg" alt="Cab603's main menu"></td>
</tr>
<tr>
<td width="50%"><img src="https://github.com/robotdevl1/Cab603/raw/media/pause.jpg" alt="The pause menu's Settings over a race"></td>
<td width="50%"><img src="https://github.com/robotdevl1/Cab603/raw/media/title-scud.jpg" alt="Scud Race Plus's title screen in Cab603"></td>
</tr>
</table>

<details>
<summary><b>Controls</b></summary>

| | Keyboard | Pad |
|---|---|---|
| Steer | ← → | left stick |
| Accelerate / brake | ↑ / ↓ | triggers |
| Shift up / down | A / Z | shoulders |
| Change view | V (F5–F8: views 1–4) | Y |
| Start / coin | 1 / 5 | Start (tap) / Back |
| Pause menu | Esc | Start (hold) |
| Widescreen on/off · fullscreen · screenshot | F9 · F11 · F12 | |

You can change all of these in the menu under **Controls**, along with a
wheel's dead zone, its full-lock angle and the force feedback strength.
`PLAY.txt` in the package has the full list.

</details>

<details>
<summary><b>Status and reporting problems</b></summary>

Cab603 is still being worked on. `PROGRESS.md` has the plan and what is
still open.

Some parts have not been tried on real hardware yet, and reports are
very welcome:
- **Wheels:** force feedback has only been tested with a virtual wheel.
- **Windows:** tested under Wine, where it gives the same races, pictures
  and saves as the Linux build, but not yet on a real Windows PC.
- **Link play:** tested with two windows on one PC, and between a PC and a
  phone, not yet across two PCs.
  It needs TCP 9178 and UDP 9179 open.

**If play slows down**, the program logs it to `save/slow.log`. Press **F10**
(on a pad: both sticks pressed in, held a second) while it is slow and keep playing for about 5 seconds: the program saves a
dump to `save/dumps/<date-time>/`. Attach the log or the folder to an issue.
(`ram.bin` in a dump is made from your ROMs, so share it with the developer
only.)

</details>

<details>
<summary><b>Building from source</b></summary>

**Linux.** Needs CMake, Ninja, a C++20 compiler, Python 3, git, SDL3, the
Vulkan loader and headers, and `glslc` (shaderc). The game-independent half,
[core603](https://github.com/robotdevl1/core603), is a git submodule at
`core/` (`git clone --recursive`, or `build.sh` fetches it):

```sh
./build.sh                       # builds into build/
build/cab603 --save save         # fullscreen; --size 1280x720 for a window
```

The tests that need no game (the recompiler against the interpreter on
random programs, settings, linked play over loopback): `ctest --test-dir build`.

**A portable Linux package** (built in an Ubuntu 24.04 container; needs Docker or Podman):

```sh
tools/build_ubuntu24.sh          # -> dist/Cab603/ and dist/Cab603.tar.gz
```

**Windows**, cross-compiled with MinGW-w64 (no Vulkan SDK needed):

```sh
core/tools/build_windows.sh --package # -> dist/Cab603-win64.zip
```

**Android** (ARM64; the NDK and JDK 17, TECHNICAL.md section 17):

```sh
core/tools/build_android.sh --app     # -> build-android-app/cab603.apk
```

Each package is checked for game data before it is made. GitHub Actions
(`.github/workflows/release.yml`) builds the releases (Linux, Windows,
Android) on Ubuntu 24.04 whenever a `v*` tag is pushed.

Developers can also run the ROM import without the window:

```sh
build/cab603_headless --import data roms      # the zips in roms/ into data/
python3 core/tools/romtool.py --list roms/*.zip    # which games your zips make
```

</details>

---

## 💖 Support the project

Cab603 is a one-person project: reverse engineering, a recompiler and a
renderer, all to bring the Model 3 cabinets home. It is free, and it always
will be.

If it has put a smile on your face, you can **buy me a coffee on Ko-fi**.
Every one helps buy the hardware to test on. The Android build is
developed on an old Pixel 3; donations would fund a current handheld of the
kind it is really aimed at (Snapdragon 8 Gen 2 class, like the AYN Thor or
Odin 2), and a force-feedback racing wheel to tune the wheel support with.

<p align="center">
<a href="https://ko-fi.com/robotdevl1"><img src="https://storage.ko-fi.com/cdn/kofi2.png?v=3" alt="Buy me a coffee at ko-fi.com" height="40"></a>
</p>

Free ways to help count too: a ⭐ on the repo, a bug report, or a clip of
your best lap.

## Sister projects

The same engine, [core603](https://github.com/robotdevl1/core603), runs two more Model 3 games:

- 🚑 **[Siren603](https://github.com/robotdevl1/Siren603)**: *Emergency Call Ambulance*
- 🎣 **[Reel603](https://github.com/robotdevl1/Reel603)**: *Get Bass: Sega Bass Fishing*

## Credits and legal

Cab603's own code is under the MIT licence (`LICENSE`). Third-party code and
the references used are listed in `THIRD_PARTY.md`.

This is a clean-room project. The board is written from how the hardware
behaves, with MAME (BSD-3-Clause; the parts adapted are credited) and
Supermodel (GPL-3; read and run for comparison only, never copied) as
references, and the game's program is studied with our own tools. No code,
tools or technical documents from other ports or recompilations are used.

**This project contains no part of any game.** The program reads your own
ROMs on your machine and makes everything it needs from them there,
including the translated program code. Do not share the ROMs or the files
made from them.

<sub>Daytona USA and Scud Race are trademarks and copyright of SEGA. Cab603 is an
unofficial fan project, not affiliated with or endorsed by SEGA. The pictures
and clips show Cab603 running the developer's own ROMs.</sub>
