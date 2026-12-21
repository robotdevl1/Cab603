#!/usr/bin/env bash
# Builds the project for this machine from the player's own ROM zips.
#   ./build.sh [ZIP...]        (default: every zip in roms/)
# Unpacks the ROMs into data/<set>/ (core/tools/romtool.py) when they are missing
# or a zip is newer, then builds with CMake into build/ (or $D2_BUILD_DIR).
# $D2_CMAKE_ARGS goes to CMake.
set -euo pipefail
cd "$(dirname "$0")"
# the core (core603) is a git submodule at core/
[ -f core/CMakeLists.txt ] || git submodule update --init core

ZIPS=("$@")
if [ ${#ZIPS[@]} -eq 0 ]; then
    for z in roms/*.zip; do [ -f "$z" ] && ZIPS+=("$z"); done
fi
need=0
[ -f data/dayto2pe/romset.json ] || need=1
for z in "${ZIPS[@]}"; do [ -f data/dayto2pe/romset.json ] && [ "$z" -nt data/dayto2pe/romset.json ] && need=1; done
if [ $need = 1 ]; then
    [ ${#ZIPS[@]} -gt 0 ] || { echo "Put your zips in roms/ (dayto2pe.zip; daytona2.zip for the dome)."; exit 1; }
    echo "[roms] ${ZIPS[*]}"
    python3 core/tools/romtool.py "${ZIPS[@]}" -o data
fi

BUILD="${D2_BUILD_DIR:-build}"
GEN=()
if [ ! -f "$BUILD/CMakeCache.txt" ] && command -v ninja >/dev/null; then GEN=(-G Ninja); fi
echo "[cmake] $BUILD"
# shellcheck disable=SC2086
cmake -S . -B "$BUILD" "${GEN[@]}" -DCMAKE_BUILD_TYPE=Release ${D2_CMAKE_ARGS:-}
cmake --build "$BUILD" --parallel
