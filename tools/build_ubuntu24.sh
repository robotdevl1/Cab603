#!/usr/bin/env bash
# A portable Linux build: built inside an Ubuntu 24.04 container and packaged
# to copy to any Linux with glibc 2.39 or newer (Bazzite, SteamOS, Fedora,
# Ubuntu 24.04...). ./build.sh builds for this machine only (Arch's glibc is
# newer than most). SDL3 and the C++ runtime go inside the program; the
# window, sound, gamepads and the Vulkan driver are found at run time.
#
#   dist/Cab603/          the folder to copy (cab603, cab603.sh, cab603-log.sh, PLAY.txt, roms/)
#   dist/Cab603.tar.gz    the same in one file
#
# Usage: tools/build_ubuntu24.sh [--with-data [ZIP...]]
# CONTAINER_ENGINE=docker or podman to pick one.
#
# By default the package holds no part of any game: the player puts their
# zips in its roms/ (or gives them on the program's ROMs screen) and the
# program makes everything from them (TECHNICAL 16). --with-data also puts
# in this machine's data made from the ROMs (data/: unpacked ROMs, logos,
# pictures; cache/: the recompiler's list of blocks; default roms/*.zip
# unpacked first when data/ has none): for the player's own machines only,
# never for sharing.
set -euo pipefail
cd "$(dirname "$0")/.."
WITH_DATA=0
if [ "${1:-}" = "--with-data" ]; then WITH_DATA=1; shift; fi

ENGINE="${CONTAINER_ENGINE:-}"
if [ -z "$ENGINE" ]; then
    for e in docker podman; do
        if command -v "$e" >/dev/null; then ENGINE="$e"; break; fi
    done
fi
[ -n "$ENGINE" ] || { echo "Docker or Podman is needed (or run ./build.sh for this machine only)."; exit 1; }

# the ROMs are unpacked on this side (python3 is here for certain)
if [ $WITH_DATA = 1 ] && [ ! -f data/dayto2pe/romset.json ]; then
    ZIPS=("$@")
    if [ ${#ZIPS[@]} -eq 0 ]; then for z in roms/*.zip; do [ -f "$z" ] && ZIPS+=("$z"); done; fi
    [ ${#ZIPS[@]} -gt 0 ] || { echo "Put your zips in roms/ (dayto2pe.zip)."; exit 1; }
    python3 core/tools/romtool.py "${ZIPS[@]}" -o data
fi

IMAGE=d2recomp-build:ubuntu24.04
echo "[container] preparing the build image ($ENGINE, $IMAGE)"
"$ENGINE" build -t "$IMAGE" - <<'IMG'
FROM ubuntu:24.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    g++ cmake ninja-build python3 ca-certificates git pkg-config \
    libvulkan-dev glslc \
    libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxfixes-dev libxss-dev libxtst-dev \
    libwayland-dev wayland-protocols libxkbcommon-dev libdecor-0-dev libegl-dev \
    libpipewire-0.3-dev libpulse-dev libasound2-dev libudev-dev libdbus-1-dev libusb-1.0-0-dev \
    && rm -rf /var/lib/apt/lists/*
IMG

BUILD=build/ubuntu24
echo "[container] building"
"$ENGINE" run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp -e D2_BUILD_DIR=$BUILD \
    -e D2_CMAKE_ARGS="-DD2_FETCH_SDL=ON" \
    -v "$PWD:/src:z" -w /src "$IMAGE" bash -c "./build.sh && cmake --build $BUILD --target cab603"

[ -f "$BUILD/cab603" ] || { echo "Nothing was built."; exit 1; }
OUT=dist/Cab603
echo "[package] $OUT"
rm -rf "$OUT"
mkdir -p "$OUT"
cp "$BUILD/cab603" "$OUT/"
strip "$OUT/cab603" 2>/dev/null || true
mkdir -p "$OUT/roms"
if [ $WITH_DATA = 1 ]; then
    # every set made here: dayto2pe; daytona2 (the dome's source); scudplus
    for set in dayto2pe daytona2 scudplus; do
        [ -f data/$set/crom.bin ] || continue
        mkdir -p "$OUT/data/$set"; cp data/$set/* "$OUT/data/$set/"
        # the recompiler's list of blocks, so the first run compiles them ahead
        if [ -f cache/$set/blocks.bin ]; then mkdir -p "$OUT/cache/$set"; cp cache/$set/blocks.bin "$OUT/cache/$set/"; fi
        # the dome and Scud's courses, if made here (an old version's is made again there)
        for pack in cache/$set/dome.bin cache/$set/scenery*.bin; do
            if [ -f "$pack" ]; then mkdir -p "$OUT/cache/$set"; cp "$pack" "$OUT/cache/$set/"; fi
        done
    done
fi
cp tools/package/PLAY.txt tools/package/cab603.sh tools/package/cab603-log.sh core/assets/fonts/OFL-Outfit.txt "$OUT/"
chmod +x "$OUT/cab603.sh" "$OUT/cab603-log.sh" "$OUT/cab603"
tar -C dist -czf dist/Cab603.tar.gz Cab603
# shareable: nothing made from a game inside (TECHNICAL 16)
if [ $WITH_DATA = 0 ]; then
    if tar tzf dist/Cab603.tar.gz | grep -E '/(data|cache)/|\.bin$' ; then echo "error: game data in the package"; exit 1; fi
    for set in dayto2pe daytona2 scudplus; do
        if [ -f data/$set/crom.bin ] && python3 - "$OUT/cab603" data/$set/crom.bin <<'CHK'
import sys
exe = open(sys.argv[1], 'rb').read(); rom = open(sys.argv[2], 'rb').read()
# 64-byte pieces of the program ROM, every 64 KB, looked for in the program
hits = sum(1 for o in range(0, len(rom) - 64, 0x10000) if len(set(rom[o:o + 64])) > 8 and rom[o:o + 64] in exe)
sys.exit(0 if hits else 1)
CHK
        then echo "error: pieces of $set's program ROM inside cab603"; exit 1; fi
    done
    echo "[check] no game data in the package"
fi
echo
echo "Done: $OUT and dist/Cab603.tar.gz ($(du -h dist/Cab603.tar.gz | cut -f1))."
echo "On the other machine: unpack it anywhere and run ./cab603.sh (or add it to Steam)."
if command -v objdump >/dev/null; then
    echo "cab603 needs glibc $(objdump -T "$OUT/cab603" | grep -oE 'GLIBC_[0-9.]+' | sort -t. -k2,2n -k3,3n -u | tail -1 | cut -d_ -f2) or newer."
fi
