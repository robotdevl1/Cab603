# 15b. CI and releases

## What you will learn

- The three workflows GitHub runs for Cab603: the tests on every push,
  the guide on every change to it, and the release on every version tag.
- How one pushed tag becomes a release with Linux, Windows and Android
  packages, and why none of them can hold a game's bytes.
- Where the version shown in the menus comes from, and why every PC in a
  linked race must have the same one.
- How the Android app is signed so a new release installs over the last,
  and what happens without the key.
- How to check a published release yourself: its packages, the version
  inside, the APK's signer.

It builds on [15a](15a-tests.md) (the tests CI runs),
[13a](../13-import/13a-import-and-sharing.md) (what may ship and how a
package is checked), [14a](../14-android/14a-build-and-vulkan.md) and
[14b](../14-android/14b-app.md) (the Android build and the app), and
the linked play's version check ([11a](../11-linked-play/11a-linked-play.md)).

## How the hardware behaves

The "hardware" here is GitHub's: runners and the rules of what they may
hold.

- **A runner is a fresh Ubuntu 24.04 machine** for each job, with nothing
  of ours on it but the checkout. It has no game: no ROMs may be in the
  repository, and none are put on a runner. What it builds and tests must
  need no game, and what it publishes must hold none.
- **A workflow runs on an event**: a push to a branch, a pull request, a
  pushed tag, or a press of "Run workflow" (`workflow_dispatch`). A job
  can be kept from some events with `if:`.
- **A tag is a name for one commit.** A `v*` tag is our release: its name
  is the version, and the commit it names is what gets built.
- **Android installs an update only over an app signed with the same
  key**; a different key means uninstalling first, which takes the app's
  saves with it. `versionCode` must rise for an update to be offered;
  `versionName` is the text the player sees.
- **Linked play** ([11a](../11-linked-play/11a-linked-play.md)) turns away a PC
  that runs another Cab603 version: two builds could run the game's frames
  differently, and lock step would split. So the version must be the same
  string on every package of one release.

## How we found it out

1. **The tests first.** Once the game-free tests existed
   ([15a](15a-tests.md)), running them on every push cost nothing and
   caught a broken build on a machine that is not the maintainer's. The
   job builds only the tests (today `core603_tests` and `cab603_tests`), with no SDL (`D2_HEADLESS_ONLY`): about
   a minute and a half on GitHub.
2. **One tag for everything.** A release is three builds for two
   kinds of machine, each package checked and each given the same
   version. Done by one pushed tag on clean machines, it happens the same
   way each time and from nothing on the maintainer's machine.
3. **The Android key.** A first release-signed APK would not install over
   the debug-signed app on the phone: same app id, different key. That set
   the rule: one key, made once and kept, used only by CI and the
   maintainer's release builds; debug builds are for testing only.
4. **The NDK on GitHub's runner.** A CI build of the APK failed
   in `core/src/core/cpu/ppc.h` on a name we did not write (below, "What went
   wrong"): the runner had its own, older NDK.
5. **The guide** was added last (2026-12-17): a `--strict` build that
   fails on a broken link, then a check that the pages hold no game bytes
   in a form CI can see without the game.

## Our design and code

**Three workflows**, in `.github/workflows/`:

| Workflow | When | What |
|---|---|---|
| `test.yml` (Tests) | every push to `main`, every pull request, by hand | builds `core603_tests` and `cab603_tests` headless-only and runs `ctest` ([15a](15a-tests.md)) |
| `guide.yml` (Guide) | a push or pull request touching `guide/`, its check or itself; by hand | `tools/dev/check_guide.py`, `mkdocs build --strict`; on `main`, publishes to GitHub Pages |
| `release.yml` (Release) | a pushed `v*` tag; by hand | Linux, Windows and Android packages; on a tag, a GitHub release with the three |

**The core's own CI**: core603 (the submodule `core/`) has its own
`test.yml`, run on every push to its repository: the core's tests on
Linux, and its **test app** `core/tests/app/` (`core603_demo`, a game
that knows no set and opens on its ROMs screen) built for Windows by
`build_windows.sh --package` (its headless tool's `--version` run under
Wine) and for Android by `build_android.sh --app`, the same scripts
Cab603's release runs. A core change that breaks the Windows or Android
build shows there, before a Cab603 release.

**A release** is a tag pushed with `main`:

```mermaid
flowchart LR
  T["git push origin main vX.Y.Z"] --> L["linux: build, ctest, package, check"]
  T --> W["windows: MinGW cross-build, package, check"]
  T --> A["android: APK, version, signing, check"]
  L --> R["release: gh release create vX.Y.Z (three files)"]
  W --> R
  A --> R
```

- **linux**: Ubuntu 24.04, SDL fetched and built in; `cab603`,
  `core603_tests` and `cab603_tests`; the tests run (a release with a failing test is never
  made); then the package `Cab603-linux-x64.tar.gz` (the program, its
  start script, `PLAY.txt`, the font's licence, an empty `roms/`). It
  prints the newest glibc the program needs (2.38 for v0.1.12).
- **windows**: cross-built with MinGW-w64 on Linux
  (`core/tools/build_windows.sh --package`; the posix thread model), renamed `Cab603-windows-x64.zip`.
- **android**: JDK 17, the NDK version pinned in
  `core/tools/build_android.sh` installed under the SDK, then
  `core/tools/build_android.sh --app [--release]` ->
  `Cab603-android-arm64.apk`.
- **release** waits for the three, takes their files and publishes them
  as "Cab603 vX.Y.Z", with notes GitHub writes from the commits.
- Run by hand (Actions > Release > Run workflow), the three build jobs run
  and keep their packages as the run's artifacts; no release is made.

**No game in a package.** CI cannot look for game bytes (it has no game
to compare with; `core/tools/dev/check_sharing.py` runs on the maintainer's
machine, [13a](../13-import/13a-import-and-sharing.md)). So each job
fails if its package holds a file *named* like game data: a `data/` or
`cache/` folder or a `.bin` in the Linux package (the Windows script
checks its own the same way), and also `roms/` or a `.zip` inside the
APK. Where the ROMs are, the package scripts also look for pieces of a
program ROM inside the program.

**The version** (`core/tools/version.cmake`, run on every build):

- The release workflow sets `CAB603_VERSION` to the tag; the script drops
  its `v`. With no tag (a local build, a run by hand) it takes
  `git describe --tags --always --dirty`: the last tag, the commits
  since, the commit, and `-dirty` for changes not committed.
- It writes one function, `cab603_version()`, into a generated source,
  and rewrites the file only when the version changed, so nothing else
  rebuilds.
- The menus show it, `--version` prints it, and linked play compares it.

**The APK's version and key** (`.github/workflows/release.yml`'s
`android` job, `core/tools/build_android.sh`):

- On a tag: `versionName` = the tag without its `v`, `versionCode` = the
  workflow's run number, which only rises. Otherwise 0.1 / 1.
- `--release` builds Gradle's release APK (not debuggable, unsigned) and
  signs it with `apksigner` from `CAB603_KEYSTORE` (a PKCS12 file;
  by default `cab603/cab603-release.p12` in the user's config folder,
  `~/.config`), `CAB603_KEYSTORE_PASS` (or else `cab603-release.pass`
  beside that key, a one-line file apksigner reads itself, so the
  password is never on a command line) and `CAB603_KEY_ALIAS` (default
  `cab603`).
- CI writes the key from the repository secret `ANDROID_KEYSTORE_BASE64`
  into the runner's temporary folder, signs, and deletes it; the password
  and alias are secrets too. Without the secret it builds a debug-signed
  APK and warns, so a fork's release still builds.
- The key is made once (`keytool -genkeypair ... -storetype PKCS12 -alias
  cab603 -keyalg RSA -keysize 4096`) and kept outside the project. Lose
  it and every player must uninstall to update.

### The files

| File | What |
|---|---|
| `.github/workflows/test.yml` | the tests on every push and pull request |
| `.github/workflows/guide.yml` | the guide's check, build and publishing |
| `.github/workflows/release.yml` | the three packages and the release |
| `core/tools/version.cmake` | the program's version, from the tag or `git describe` |
| `core/tools/build_android.sh` | the APK; `--release` signs it |
| `android/app/build.gradle` | `core603.versionName` / `versionCode` from the command line |
| `core/tools/build_windows.sh` | the Windows build and its package |
| `core/.github/workflows/test.yml` | the core's tests, and its test app for Windows and Android |
| `core/tests/app/` | the core's test app (`core603.conf`, an empty `app::GameModule`) |

## Try it

**Setting up.** In the folder `try` beside `build/`. Only `cmake`,
`ninja` and a compiler for the first part; GitHub's `gh` (signed in) for
the release; the Android SDK's build-tools (`apksigner`, `aapt`) for the
APK. The times below are from the laptop with another heavy program
running beside it: expect yours to be shorter.

**The version.** The script alone, as a build runs it, then as the
release workflow runs it:

```sh
cmake -DOUT=ver.cpp -DSRC=.. -P ../tools/version.cmake && tail -1 ver.cpp
CAB603_VERSION=v1.2.3 cmake -DOUT=ver.cpp -DSRC=.. -P ../tools/version.cmake && tail -1 ver.cpp
```

```text
const char* cab603_version() { return "0.1.12-25-g56a56c1"; }
const char* cab603_version() { return "1.2.3"; }
```

25 commits after v0.1.12, at commit `56a56c1`; from a tag, the tag
without its `v`.

**The Tests job, here.** Its two commands, in a build folder of their
own:

```sh
cmake -S .. -B ci-build -G Ninja -DCMAKE_BUILD_TYPE=Release -DD2_HEADLESS_ONLY=ON > /dev/null
cmake --build ci-build --target core603_tests cab603_tests --parallel | tail -1
ctest --test-dir ci-build --output-on-failure | tail -3
```

```text
[99/99] Linking CXX executable cab603_tests
100% tests passed out of 2

Total Test time (real) =  14.03 sec
```

Some minutes from nothing (the fetches included; 4 minutes 41 seconds
once timed). The tests take 8 seconds on the idle laptop; here a
game-level run had the CPU.

**A published release.** The last four release runs, then v0.1.12's
files:

```sh
gh run list -R robotdevl1/Cab603 --workflow release.yml -L 4 | cut -f1,2,4,5,8
gh release view v0.1.12 -R robotdevl1/Cab603 --json name,assets \
  --jq '.name, (.assets[] | "\(.name) \(.size)")'
mkdir rel && gh release download v0.1.12 -R robotdevl1/Cab603 -D rel
```

```text
completed	success	Release	v0.1.12	5m9s
completed	success	Release	v0.1.11	4m29s
completed	success	Release	v0.1.10	4m57s
completed	success	Release	v0.1.9	5m36s
Cab603 v0.1.12
Cab603-android-arm64.apk 6292281
Cab603-linux-x64.tar.gz 3480693
Cab603-windows-x64.zip 3261796
```

About five minutes from tag to release. **CI's own checks, on what it
published**: the Linux package's list and its game-data test, the APK's:

```sh
tar tzf rel/Cab603-linux-x64.tar.gz
tar tzf rel/Cab603-linux-x64.tar.gz | grep -E '/(data|cache)/|\.bin$' || echo "no game data"
unzip -l rel/Cab603-android-arm64.apk | grep -E '(data|roms|cache)/|\.(bin|zip)$' || echo "no game data"
tar -C rel -xzf rel/Cab603-linux-x64.tar.gz && rel/Cab603/cab603 --version
```

```text
Cab603/
Cab603/cab603.sh
Cab603/OFL-Outfit.txt
Cab603/cab603
Cab603/PLAY.txt
Cab603/roms/
no game data
no game data
Cab603 0.1.12
```

The version inside is the tag's, so every PC that installed v0.1.12 can
race the others.

**The APK's signer and version**, with the SDK's build-tools:

```sh
BT=~/Android/Sdk/build-tools/34.0.0
$BT/apksigner verify --print-certs rel/Cab603-android-arm64.apk 2>/dev/null | grep DN:
$BT/aapt dump badging rel/Cab603-android-arm64.apk | head -1 | grep -oE "name='[^']*' versionCode='[0-9]+' versionName='[^']*'"
$BT/aapt dump badging rel/Cab603-android-arm64.apk | grep -c application-debuggable
```

```text
Signer #1 certificate DN: CN=Cab603
name='org.cab603.app' versionCode='17' versionName='0.1.12'
0
```

The project's key; `versionCode` 17 is the run number; not debuggable.

**Signing your own.** A throwaway key (good for 30 days), a release
build signed with it, a version given as CI gives one:

```sh
keytool -genkeypair -keystore try-key.p12 -storetype PKCS12 -alias cab603 -keyalg RSA \
  -keysize 2048 -validity 30 -dname CN=Try -storepass trytry -keypass trytry
cd .. && CAB603_KEYSTORE=$PWD/try/try-key.p12 CAB603_KEYSTORE_PASS=trytry \
  CAB603_VERSION_NAME=0.0.1-try CAB603_VERSION_CODE=5 core/tools/build_android.sh --app --release | tail -1; cd try
cp ../build-android-app/cab603.apk mine.apk
$BT/apksigner verify --print-certs mine.apk 2>/dev/null | grep DN:
$BT/aapt dump badging mine.apk | head -1 | grep -oE "versionCode='[0-9]+' versionName='[^']*'"
```

```text
build-android-app/cab603.apk
Signer #1 certificate DN: CN=Try
versionCode='5' versionName='0.0.1-try'
```

A minute with the native build already made. This APK will not install
over the release's app (another key), nor the release's over it: that is
the rule above, seen from the other side. Without a key, `--release`
stops at once (a config folder with no key in it):

```sh
(cd .. && env -u CAB603_KEYSTORE -u CAB603_KEYSTORE_PASS XDG_CONFIG_HOME=/tmp/no-key \
  core/tools/build_android.sh --app --release | tail -1)
```

```text
--release needs the key (/tmp/no-key/cab603/cab603-release.p12) and its password: CAB603_KEYSTORE_PASS or /tmp/no-key/cab603/cab603-release.pass (TECHNICAL 17).
```

**Making a release** (the maintainer's, for reference): from a clean
`main` with the docs committed,

```sh
git tag -a vX.Y.Z -m "vX.Y.Z: what is new"
git push origin main vX.Y.Z
gh run watch $(gh run list --workflow release.yml -L 1 --json databaseId --jq '.[0].databaseId')
gh release view vX.Y.Z
```

Only `main` and the tag are pushed, never `--all`: other branches hold
history that is not published.

## What went wrong

!!! example "A macro from the runner's NDK"
    A CI build of the APK failed in `core/src/core/cpu/ppc.h`, on
    `Bus::PAGE_MASK`. GitHub's runner sets `ANDROID_NDK_HOME` to its own
    NDK (27.3), whose `bits/page_size.h` defines a `PAGE_MASK` macro; the
    preprocessor replaced our constant's name with a number. The build
    script now takes the NDK version it pins whenever that is installed
    under the SDK (the workflow installs it), and the runner's only
    otherwise. Local builds had the pinned NDK all along, so only CI saw it.

!!! example "A release build over a debug build"
    The first release-signed APK would not install over the debug-signed
    app on the phone: the same app id, another key. The debug app was
    uninstalled first, and from then on the phone keeps the
    release's app; debug builds are tested by uninstalling first
    ([14b](../14-android/14b-app.md)).

!!! example "A missing key found last"
    Written for this chapter, the Try it found that `--release` without a
    key built the whole native library first and only then said the key
    was missing. The checks for the key and for JDK 17 now come before
    the build.

## Where the detail is

TECHNICAL.md 16 "Making a release", 17 "The APK in CI and its signing
key", 18 "The tests without a game" and "The guide's build and check";
`.github/workflows/`; `core/tools/version.cmake`; `core/tools/build_android.sh`.
