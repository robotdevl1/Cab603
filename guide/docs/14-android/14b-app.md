# 14b. The app

## What you will learn

- How the window program becomes an Android app: SDL inside one shared
  library, a small Java activity, and a Gradle build that compiles no
  native code.
- Where the app keeps its files, how it is started with options for a
  test, and what its log says.
- How the launcher icon is drawn: our own pixel art, written out as vector
  drawables by a script.
- How the player gives the app their zips from the phone's files, and how
  the menus fit a phone and a pad.
- What happens when the player leaves the app (HOME, the screen off, a
  call), and how it comes back.
- What Wi-Fi link play needed on the phone, and a linked race between a
  laptop and the phone.

It builds on [14a](14a-build-and-vulkan.md) (the board and the renderer on
the phone), [8a](../8-front-end/8a-menus.md) (the menus),
[13a](../13-import/13a-import-and-sharing.md) (the import) and
[11a](../11-linked-play/11a-linked-play.md) (linked play).

## How the hardware behaves

Here "the hardware" is Android:

- **An app is Java first.** Android starts an activity (a Java class); C++
  comes in as a shared library that the activity loads. SDL ships such an
  activity, `SDLActivity`, which loads the libraries it is told to and
  runs the program's `main` on a thread of its own.
- **An app has its own folder** on the shared storage,
  `Android/data/<app id>/files`, which it needs no permission to use and
  which `adb push` and `adb pull` reach.
- **Files the player picks come as addresses, not paths.** The system's
  picker answers with `content://` addresses; only the app that asked may
  read them, through Android's content resolver. The address may name the
  file (`raw:/storage/.../dayto2pe.zip`) or only an id.
- **The app's surface comes and goes.** Leaving the app takes its window
  away; coming back gives a new one. A Vulkan surface made from a window
  that has gone is lost (`VK_ERROR_SURFACE_LOST_KHR`).
- **Android may end an app that is away** without telling it: anything
  that matters is saved before.
- **The screen is upright to the GPU.** A phone held sideways reports a
  surface already turned (2160 by 1080 on the Pixel 3) with a transform of
  90 degrees, which the program may draw itself (pre-rotation) or leave to
  the compositor.
- **Network use needs permissions** in the manifest, and Wi-Fi may drop
  broadcast packets to save power unless some app holds a *multicast
  lock*.

## How we found it out

1. **SDL's own way.** SDL 3's Android notes and its Java files: the
   activity's `getLibraries()` names the libraries, `getArguments()` gives
   `main` its arguments. Our CMake already fetched SDL's source; its Java
   files and Gradle wrapper were taken from there at build time.
2. **The app on the phone**, debug-signed and installed with `adb install`;
   its `log.txt` read with `adb shell cat`, pictures taken with
   `adb exec-out screencap`, the menus driven by `input keyevent` and
   `input tap`, and the program's own scripted keys (`M3_UI_SCRIPT`).
3. **Leaving and returning**: HOME, the power button, then `am start`; the
   CPU read with `top` (per thread with `top -H`). That showed the first
   surprise: the game thread ran on behind the menu while SDL held the
   main thread. Adding a `case` for SDL's life events to the event loop
   did nothing: reading SDL 3.2's source showed it never queues them (they
   reach only *event watches*, called at once on the thread that sends
   them).
4. **The picker**: the ROMs page's button opened Android's document
   picker; `log.txt` showed the addresses it returned.
5. **Link play**: the first join timed out. `adb shell nc` reached the
   laptop, so the network was there; `dumpsys netpolicy` showed the test
   phone's firewall rejecting our app's uid (below).

## Our design and code

**The build** (`core/tools/build_android.sh --app`):

- CMake builds the window program `cab603` as a shared library,
  `libmain.so`, with SDL 3.2 linked in statically and the C++ library
  static too; then strips it (about 41 MB to 6 MB).
- Gradle runs on `android/` with **SDL's own Gradle wrapper and Java
  files from the fetched SDL source**: nothing of SDL is in our git, and
  the Java side is always the same version as the library. Gradle builds
  no native code; it packs the stripped library. minSdk 31 (Android 12),
  compileSdk 33, JDK 17.
- A local build is version 0.1 / 1 and debug-signed. A release (a `v*`
  tag) builds it in CI, takes the version from the tag and the run number,
  and signs it with the project's key: Android installs an update only
  over an app signed with the same key, so a release build and a debug
  build do not replace each other.

**The app** (`android/`, the core's template, filled by Cab603's
`src/games/android/`: the id, the activity's name, the app's name and the icon):

- Id `org.cab603.app`; `Cab603Activity` extends the core's `GameActivity`,
  which extends `SDLActivity`, loads only
  `main`, and turns an `args` string from the launch into `main`'s
  arguments (split at spaces), so tests start it with the same options as
  on the PC.
- The manifest asks for `INTERNET`, `ACCESS_NETWORK_STATE`,
  `ACCESS_WIFI_STATE` and `CHANGE_WIFI_MULTICAST_STATE`: link play.
- It holds a multicast lock, named `cab603-link`, from `onResume` to
  `onPause`: only while the app is in front.

**Start-up** (`core/src/core/app/run.cpp`, `__ANDROID__`; the window and surface `core/src/core/app/window.cpp`):

- `chdir` to the app's folder (`/sdcard/Android/data/org.cab603.app/files`),
  `roms/ data/ save/ cache/` made, standard output and error to `log.txt`
  there, line by line.
- Landscape both ways (`SDL_HINT_ORIENTATIONS`); without it SDL lets a
  resizable window turn upright. Android's Back key arrives as Escape.
- The first surface waits until the window is really there. SDL's window
  property for the Android window is set when a surface comes but not
  cleared when it goes, so an event watch keeps an `in_background` flag
  as well; and the surface is made from the activity's own surface,
  through a reference we hold, not SDL's (started with the phone locked,
  the window went between the check and the call: a case in
  [14c](14c-speed-and-heat.md)).
- **The swapchain is not pre-rotated**: the surface's sideways size is
  used as it is and the compositor turns the picture. Present then answers
  `VK_SUBOPTIMAL_KHR` every time; that is not taken as a reason to make
  the swapchain again.
- **A lost surface** marks the swapchain lost; each picture after asks
  for a new surface until there is a window, and makes the swapchain anew.
- **The phone's defaults** (`Settings()` on Android): the picture drawn
  720 lines high and scaled up (the Display menu's Resolution), no
  multisampling, no bloom, the arcade's texture filter. The menus are laid
  out at that size too.

**The icon** (`tools/dev/make_icon.py`): a rev counter drawn on a 64 by 64
grid (a chrome rim, a dial red from 7, the needle at 7.5, an amber gear
display "2") on a carbon weave. The script writes the adaptive icon's two
vector drawables, one path per colour and one rectangle per run of pixels,
so it is sharp at every density. The dial sits inside the adaptive icon's
66 dp safe circle, so no launcher's mask clips it. The XML is never edited
by hand: the script is changed and run again.

**The zips from the phone's files** (`app::ZipCopy`, `core/src/core/app/zip_copy.h`):

- The ROMs page's "Choose zips…" calls SDL's file dialog, as on the PC;
  on Android it is the document picker, the zip filter becoming the type
  `application/zip`.
- Our import reads plain files, but SDL can open a `content://` address.
  `ZipCopy` copies each picked zip on a thread of its own, in 1 MB blocks,
  to `roms/picked-<name>.zip` (written as `.part` first, then renamed into
  place). The name is the address's last part when that ends in `.zip`,
  else a number: the import knows a set by its chips' CRCs, so the name
  does not matter. The page shows the megabytes copied meanwhile; then the
  import looks in `roms/` again.
- **The copies are removed** when an import ends with no game left waiting
  for another zip (Scud Race Plus waits for `scud.zip`): every
  `roms/picked-*`, this run's and earlier ones'. Zips the player put in
  `roms/` themselves are never removed.

**The menus on a phone** (`core/src/core/ui/frontend.cpp`, `#ifdef __ANDROID__`): no
Fullscreen row; Quit says "Close the app."; the help names the pad's Back
and Start and "this phone"; the ROMs page names the app's folder. Touch
arrives as mouse clicks, and without a pad the keys' line speaks of tapping
and the phone's own back. Link play's address row opens the on-screen
keyboard. On a pad: the D-pad or left stick moves, A chooses, B or Back
returns, Start held opens the pause menu, and both sticks pressed in for a
second make a state dump.

**Away and back** (`app::Window::away_hold`, `came_back` in `core/src/core/app/window.h`; the game thread in `core/src/core/app/run.cpp`):

- The event watch, called the moment Android tells SDL, sets
  `in_background` and `away_hold` when the app is leaving, and clears
  `in_background` and sets `came_back` when it is in front again.
- The game thread holds while either of the first two is set, the game's
  clock kept from jumping. On the first held frame it saves the EEPROM
  (not in a linked race, whose EEPROM is the link's) and logs
  `app away: board held, EEPROM saved`, flushed, so the line survives a
  kill.
- The main loop takes `came_back` at the top of each pass: in a race it
  opens the pause menu and clears the sound's queue; then it clears
  `away_hold` and logs `app back`. The board stays held until the pause
  menu is up, so the player returns to a paused race, not to a car in the
  wall.
- A linked race is not held: the others are in lock-step with us.
- Work already started goes on while away: PREPARE's jobs (the logos, the
  dome, Scud's packs) and the recompiler's queue. They are made once;
  stopping them would only make the player wait later.

**Link play on Wi-Fi**: the permissions and the multicast lock above.
Nothing else in the link changed: the phone is one more cabinet.

### The files

| File | What |
|---|---|
| `core/tools/build_android.sh` | `--app`: `libmain.so`, stripped, then Gradle -> `build-android-app/cab603.apk` |
| `android/app/build.gradle`, `android/app/src/main/AndroidManifest.xml` | the core's template: versions, permissions; reads the game's folder (`-Pgame.dir`) |
| `android/app/src/main/java/org/core603/GameActivity.java` | SDL's activity: the library, the launch's options, the multicast lock |
| `src/games/android/` | Cab603's part: `game.properties` (id, activity), `res/` (name, icon), `Cab603Activity` |
| `tools/dev/make_icon.py` | the icon -> `src/games/android/res/drawable/ic_tacho.xml`, `ic_background.xml` |
| `core/src/core/app/run.cpp` | the folder and `log.txt`, the game thread away and back |
| `core/src/core/app/window.*`, `zip_copy.h` | the surface, the GPU driver's trial, the away watch; `ZipCopy` |
| `core/src/core/ui/frontend.cpp` | the phone's rows and help |
| `.github/workflows/release.yml` | the release's APK, version and signing |

## Try it

**Setting up**: as in [14a](14a-build-and-vulkan.md), the folder `try`
beside `build/` and the phone on USB with debugging on. The phone also
needs the app with its games made (from the release, or the APK below
installed and given the zips), unlocked and awake. While testing,
`adb shell svc power stayon usb` keeps it awake on USB
(`svc power stayon false` after). `L` is the app's log:

```sh
L=/sdcard/Android/data/org.cab603.app/files/log.txt
```

**The build** (the first time takes longer: Gradle and its Android plugin
are downloaded), then what is in the APK:

```sh
../tools/build_android.sh --app 2>&1 | tail -1
~/Android/Sdk/build-tools/34.0.0/aapt dump badging ../build-android-app/cab603.apk | grep -E "^package|sdkVersion|uses-permission|application-label:|launchable"
unzip -l ../build-android-app/cab603.apk | grep -E 'libmain|ic_tacho|ic_background|classes'
```

```text
build-android-app/cab603.apk
package: name='org.cab603.app' versionCode='1' versionName='0.1' platformBuildVersionName='13' platformBuildVersionCode='33' compileSdkVersion='33' compileSdkVersionCodename='13'
sdkVersion:'31'
uses-permission: name='android.permission.VIBRATE'
uses-permission: name='android.permission.INTERNET'
uses-permission: name='android.permission.ACCESS_NETWORK_STATE'
uses-permission: name='android.permission.ACCESS_WIFI_STATE'
uses-permission: name='android.permission.CHANGE_WIFI_MULTICAST_STATE'
application-label:'Cab603'
launchable-activity: name='org.cab603.app.Cab603Activity'  label='Cab603' icon=''
     1692  1981-01-01 01:01   classes.dex
     2316  1981-01-01 01:01   classes2.dex
    97396  1981-01-01 01:01   classes3.dex
  6143248  1981-01-01 01:01   lib/arm64-v8a/libmain.so
    98480  1981-01-01 01:01   res/drawable/ic_background.xml
    64660  1981-01-01 01:01   res/drawable/ic_tacho.xml
```

The whole program is the 6 MB library; the Java is SDL's and our small
activity. (`VIBRATE` is SDL's own, for rumble.) This build is
debug-signed; installing it over a release-signed app is refused: we kept
the app from the release on the phone for the runs below.

**The icon**, as Android shows it, one pixel a unit, then four times
bigger to look at:

```sh
../tools/dev/make_icon.py --preview icon.ppm
magick icon.ppm -filter point -resize 400% icon.png
git status --short ..
```

The script wrote the two drawables again; `git status` prints nothing,
because they came out the same. `icon.png` is the rev counter on its
carbon weave; on the Pixel 3's home screen the launcher's round mask
leaves the rim whole.

**The app's folder and its phone defaults:**

```sh
adb shell ls /sdcard/Android/data/org.cab603.app/files
adb shell 'grep -E "render_height|msaa|bloom" /sdcard/Android/data/org.cab603.app/files/save/settings.ini'
```

```text
cache
data
log.txt
roms
save
msaa = 1
render_height = 720
bloom = 0
```

**Started with options**, as a test: the title, the main menu, Play, and
the presses and autopilot of the PC's commands:

```sh
adb shell am force-stop org.cab603.app
adb shell am start -n org.cab603.app/.Cab603Activity --es args "'--env M3_UI_SCRIPT=6:Return,8:Return --press-menu 1300:coin,1400:start,1500-1560:start,2200-2260:start --drive 2900'" > /dev/null
sleep 80
adb shell cat $L | grep -v 'out of range' | head -12
```

```text
env: M3_UI_SCRIPT=6:Return,8:Return
swapchain 2160x1080 (surface 2160x1080, transform 2, window 2160x1080)
GPU: Adreno (TM) 630 (Vulkan 1.1: render passes)
recompiler: cache/dayto2pe/code-android-arm64.bin unreadable or not for this build, ignored
Low latency audio enabled
title picture: 2160x1080 in 388 ms
swapchain 2160x1080 (surface 2160x1080, transform 2, window 2160x1080)
music: Scud's selects tune carried over Daytona's selects (frame 1425, 25.3 s)
our course select: Scud Race's 0
Scud course 0's scenery: loaded
our course select: course 0's scenery ready
course: Scud Race's 0
```

The two quote levels matter: the PC's shell takes the double quotes,
the phone's shell the single ones, and the activity gets one string to
split. The surface is the sideways 2160 by 1080 (transform 2 is Vulkan's
"rotate 90"). The kept code was v0.1.11's, so this first start of v0.1.12
made it again. This phone's Game row was set to Daytona with Scud's
courses, so the race was on Scud's BEGINNER DAY. (The `out of range`
lines are MIR's, [14a](14a-build-and-vulkan.md).)

**Away and back**, in that race: HOME, the app's CPU and log, then back:

```sh
adb shell input keyevent HOME; sleep 5
P=$(adb shell pidof org.cab603.app)
adb shell top -b -n 1 -p $P | tail -1 | awk '{print "away: " $9 "% CPU"}'
adb shell cat $L | grep '^app'
adb shell am start -n org.cab603.app/.Cab603Activity > /dev/null; sleep 4
adb shell cat $L | grep '^app'
adb exec-out screencap -p > back.png
```

```text
away: 221% CPU
app away: board held, EEPROM saved (frame 4867)
Warning: Activity not started, its current task has been brought to the front
app away: board held, EEPROM saved (frame 4867)
app back: the board goes on (frame 4867)
```

`back.png` shows the race greyed under the pause menu, at the frame it
was left. The 221% is not the board: see What went wrong. With HOME
pressed again and half a minute left:

```sh
adb shell input keyevent HOME; sleep 30
adb shell top -b -n 1 -p $P | tail -1 | awk '{print "away: " $9 "% CPU"}'
adb shell 'dumpsys wifi | grep -A1 "Multicast Locks"'
adb shell am start -n org.cab603.app/.Cab603Activity > /dev/null; sleep 3
adb shell 'dumpsys wifi | grep -A1 "Multicast Locks"'
```

```text
away: 0.0% CPU
Multicast Locks held:

Warning: Activity not started, its current task has been brought to the front
Multicast Locks held:
    Multicaster{cab603-link uid=10240}
```

**A zip from the phone's files**: the game's zip in the phone's Download
folder; the main menu, five rows down to ROMs, its page, and "Choose
zips…":

```sh
adb shell am force-stop org.cab603.app
adb shell am start -n org.cab603.app/.Cab603Activity --es args "'--env M3_UI_SCRIPT=6:Return,8:Down,8.3:Down,8.6:Down,8.9:Down,9.2:Down,10:Return,13:Return'" > /dev/null
sleep 18; adb shell dumpsys window | grep -o 'mCurrentFocus=[^ ]* [^ ]* [^ ]*'
```

```text
mCurrentFocus=Window{35fe738 u0 com.android.documentsui/com.android.documentsui.picker.PickActivity}
```

Android's picker is in front, open on Downloads: the zip can be chosen,
the APKs beside it are greyed. A tap on the zip (the first tile on the
Pixel 3, landscape) picks it and returns:

```sh
adb shell input tap 294 870; sleep 5
adb shell dumpsys window | grep -o 'mCurrentFocus=[^ ]* [^ ]* [^ ]*'
adb shell cat $L | grep '^zips'
adb shell ls /sdcard/Android/data/org.cab603.app/files/roms
```

```text
mCurrentFocus=Window{d83615c u0 org.cab603.app/org.cab603.app.Cab603Activity}
zips: copied content://com.android.providers.downloads.documents/document/msf%3A1000000456 to roms/picked-1.zip
zips: removed the copy roms/picked-1.zip
dayto2pe.zip
daytona2.zip
scud.zip
scudplus.zip
```

The address named no file, so the copy was `picked-1.zip`; the game was
already made, so the page said "Nothing new in these zips" and the copy
went. The four zips left are the ones put in `roms/` by USB, kept.

**A linked race, the laptop and the phone**: the laptop hosts headless
(its build is newer than the release, so it claims the app's version:
both sides must be the same, [11a](../11-linked-play/11a-linked-play.md));
the app goes to Link play and joins the race it hears; both use the same
presses, by the board's frame:

```sh
rm -rf s1 lh && mkdir s1 && cp eeprom.bin s1/ && P=300:coin,350:start,500-560:start,1200-1260:start,1900-3000:gas
M3_LINK_VERSION=0.1.12 ../build/cab603_headless --link host --frames 3000 --shot 3000 --gpu 496x384 --out lh --save s1 --no-sound --press $P > lh.txt 2>&1 &
adb shell am force-stop org.cab603.app; adb shell am start -n org.cab603.app/.Cab603Activity --es args "'--env M3_UI_SCRIPT=6:Return,8:Down,9:Return,12:Down,12.5:Return --press-menu $P --shot-at 3000 --shot-dir shots'" > /dev/null
wait; grep -E '^link|frames in' lh.txt | sed 's/; pc.*//'; sleep 3; adb shell cat $L | grep -v 'out of range' | grep -E 'link|shot|picture'
adb pull -q /sdcard/Android/data/org.cab603.app/files/shots/f003000.png phone3000.png
magick phone3000.png -resize 496x248 p.png; magick lh/f03000.png p.png -gravity center +append linked.png
```

```text
link: hosting on port 9178, waiting for 2 cabinets
link: cabinet 2 joined
link: cabinet 1 of 2
3000 frames in 69.1 s (75% of real time)
title picture: 2160x1080 in 419 ms
link: cabinet 2 of 2
picture: shots/f003000.png
```

`linked.png`: the same moment of one BEGINNER rolling start, the laptop's
car 2nd of 2 and the phone's 1st, each car in the other's picture. The
host ran at 75% of real time: lock-step holds it to the phone's pace.
When the host's run ends, the app goes back to Link play with "The link
was lost".

## What went wrong

!!! example "Leaving the app never paused anything"
    The first version paused on SDL's "entering background" event in the
    main loop. It never ran: SDL 3.2 sends the app's life events only to
    event watches, and SDL meanwhile blocks the main thread in its event
    pump until the app returns. Our game thread ran on alone: the attract
    at full speed, a race with nobody playing. The watch now sets the
    flags; the game thread, not the main one, does the holding.

!!! example "221% while away"
    Five seconds after HOME the app used two cores. `top -H` put it on the
    recompiler's three `jit` threads (low priority), finishing the blocks
    queued at the start: the first start of a new version, its kept code
    being made again. The board itself was held; half a minute later the
    app was at 0.0%. Queued translation, like PREPARE's jobs, runs out
    rather than being thrown away.

!!! example "The firewall on the test phone"
    The first join timed out though `adb shell nc` reached the laptop.
    The Pixel 3 runs a privacy ROM whose firewall gives new apps no
    network: `dumpsys netpolicy` showed our uid's policy `REJECT_ALL`. The
    maintainer allowed it in the phone's settings. An app installed
    afresh (uninstalled first) gets a new uid and is blocked again; an
    update with `adb install -r` keeps it. Every uid's line there reads
    `blocked=RESTRICTED_MODE`; what matters is the policy and `effective=`.

!!! example "The address that names no file"
    On the first test the picker's address ended in the file's path
    (`raw:/storage/emulated/0/Download/dayto2pe.zip`) and the copy was
    named after it. Picked again from the same folder, it was a media
    store id (`msf:1000000456`). The copy is numbered then; nothing reads
    its name, since sets are known by their chips' CRCs.

!!! example "A debug build will not replace the release"
    `adb install -r` of a locally built APK over the app from the release
    fails: the keys differ. Uninstalling first loses the made games, the
    saves and the kept code (and, on the test phone, the firewall's
    rule). For the runs here we kept the release's app; a change to the
    app is tested by uninstalling, or waits for a release.

!!! example "Two Returns too close"
    Scripting the ROMs page and its "Choose zips…" with Returns one second
    apart, the second was lost while the page opened, and a tap meant for
    the picker landed on the main menu's Quit. Three seconds apart, and the
    focused window's name checked before tapping, it works. The menus' key
    line still reads "ESC BACK" on the phone (Back is Escape there): a
    small item left open.

## Where the detail is

TECHNICAL.md 17 "Android": "Phase 3: the app", "The app's icon",
"Rebuilding the app and putting it on the phone (how-to)", "The APK in CI
and its signing key", "Phase 4: the zips and the menus", "Phase 5: the app
away", "Phase 5: Wi-Fi link play";
`docs/ANDROID.md` (the plan); `android/`, `core/tools/build_android.sh`,
`tools/dev/make_icon.py`, `core/src/core/app/run.cpp`.
