#!/usr/bin/env bash
# The game-level regression check (TECHNICAL 18 "The tests"): scripted races
# with the player's ROMs, each compared with the same race recorded before on
# this machine. Needs data/ (the ROMs unpacked), the EEPROMs in ref/, and
# build/ current (ninja -C build). The recordings come from the ROMs, so they
# live in ref/regress/ (never committed). The ROM-free tests are
# build/core603_tests and build/cab603_tests (CTest, CI).
#   tools/dev/regress.sh              every run, then the exactness checks
#   tools/dev/regress.sh pe sb        only those runs (no exactness checks)
#   tools/dev/regress.sh --accept [NAME...]   take this machine's new results as the recording
#   tools/dev/regress.sh --list       the runs
# A run passes when the RAM at its end is the same and its pictures differ in
# under 0.1% of their pixels. The pictures that changed: out/regress/changes.png.
# Without ref/ (a player's machine): REGRESS_PE_NV, REGRESS_BOTE_NV,
# REGRESS_SCUD_NV name SINGLE EEPROMs (a 600-frame run from an empty save
# folder makes one), REGRESS_REF the recordings' folder.
set -uo pipefail
cd "$(dirname "$0")/../.."

PE_NV=${REGRESS_PE_NV:-ref/mame-nv-single/dayto2pe/eeprom}
BOTE_NV=${REGRESS_BOTE_NV:-ref/nv-ours/daytona2-single.bin}
SCUD_NV=${REGRESS_SCUD_NV:-ref/nv-ours/scudplus-single.bin}
REF=${REGRESS_REF:-ref/regress}
RACE='1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-4200:gas'
SB_SPECIAL='1300:coin,1400:start,1500-2100:a0=b0,1500-2100:start,1900-1910:gas,2900-4200:gas'
SHOTS=1500,3000,4200
# name | EEPROM | arguments
RUNS=(
  "pe|$PE_NV|--press $RACE"
  "dome|$PE_NV|--dome --press $RACE"
  "scud_medium|$PE_NV|--scud-course 1 --press $RACE"
  "sb|$PE_NV|--scud-course 4 --press $RACE"
  "sb_cat|$PE_NV|--scud-course 4 --press $SB_SPECIAL"
  "bote|$BOTE_NV|--data data/daytona2 --press $RACE"
  "scudplus|$SCUD_NV|--data data/scudplus --press $RACE"
)

accept=0; exact=1; want=()
for a in "$@"; do
  case "$a" in
    --accept) accept=1 ;;
    --list) for r in "${RUNS[@]}"; do echo "${r%%|*}"; done; exit 0 ;;
    -h|--help) sed -n '2,18p' "$0"; exit 0 ;;
    *) want+=("$a"); exact=0 ;;
  esac
done
B=${REGRESS_BUILD:-build}   # the build to check (default build/)
[ -x $B/cab603_headless ] || { echo "$B/cab603_headless missing: ninja -C $B"; exit 2; }

# one check at a time in this folder (out/check.lock; a second waits: it would
# clear the first's runs). As core603's tools/dev/check_lock.sh
if [ "${CHECK_LOCK_HELD:-}" != "$PWD" ]; then
  mkdir -p out
  exec 9>>out/check.lock
  if ! flock -n 9; then
    echo "another check runs in this folder, waiting for it: $(cat out/check.lock)" >&2
    flock -w 3600 9 || { echo "still running after an hour: given up" >&2; exit 3; }
  fi
  echo "$0 $*, pid $$, since $(date '+%F %T')" > out/check.lock
  export CHECK_LOCK_HELD=$PWD
fi

OUT=out/regress
mkdir -p "$OUT"
start=$(date +%s)
pids=()
run_one() {   # name eeprom args...
  local name=$1 nv=$2; shift 2
  local d=$OUT/$name
  rm -rf "$d"; mkdir -p "$d/save"
  [ -f "$nv" ] || { echo "$name: no EEPROM $nv" > "$d/error"; return; }
  cp "$nv" "$d/save/eeprom.bin"
  # shellcheck disable=SC2086
  $B/cab603_headless --frames 4200 --shot $SHOTS --gpu 496x384 --bloom --dump-ram "$d/ram.bin" \
    --out "$d" --save "$d/save" --no-sound --drive 2900 "$@" > "$d/log.txt" 2>&1 \
    || echo "$name: cab603_headless failed (exit $?), see $d/log.txt" > "$d/error"
}
names=()
for r in "${RUNS[@]}"; do
  IFS='|' read -r name nv args <<< "$r"
  if [ ${#want[@]} -gt 0 ] && [[ ! " ${want[*]} " =~ " $name " ]]; then continue; fi
  names+=("$name")
  # shellcheck disable=SC2086
  run_one "$name" "$nv" $args &
  pids+=($!)
  if [ ${#pids[@]} -ge 2 ]; then wait "${pids[0]}"; pids=("${pids[@]:1}"); fi
done
wait
[ ${#names[@]} -gt 0 ] || { echo "no run named ${want[*]} (--list)"; exit 2; }

status=0
python3 core/tools/dev/regress_compare.py "$OUT" "$REF" $([ $accept = 1 ] && echo --accept) "${names[@]}" || status=1

if [ $exact = 1 ] && [ $accept = 0 ]; then
  echo "exactness (TECHNICAL 7, 8):"
  if core/tools/dev/jit_exact.sh 3000 2>&1 | tail -1 | grep -q EXACT; then echo "  recompiler = interpreter: ok"
  else echo "  recompiler = interpreter: FAILED (core/tools/dev/jit_exact.sh 3000)"; status=1; fi
  for v in "" 1; do
    rm -rf "$OUT/poll$v"; mkdir -p "$OUT/poll$v"; cp "$PE_NV" "$OUT/poll$v/eeprom.bin"
    env ${v:+M3_NO_POLL_SKIP=1} M3_NO_JIT=1 M3_PC_FILE="$OUT/poll$v/pc.bin" $B/cab603_headless --frames 3000 \
      --pc-hist 0 --dump-ram "$OUT/poll$v/ram.bin" --out "$OUT/poll$v" --save "$OUT/poll$v" --no-sound \
      --press 1300:coin,1400:start,2900-3000:gas > "$OUT/poll$v/log.txt" 2>&1 &
  done
  wait
  if cmp -s "$OUT/poll/pc.bin" "$OUT/poll1/pc.bin" && cmp -s "$OUT/poll/ram.bin" "$OUT/poll1/ram.bin"; then
    echo "  poll-loop skip = none: ok"
  else echo "  poll-loop skip = none: FAILED ($(cmp "$OUT/poll/ram.bin" "$OUT/poll1/ram.bin" | head -1))"; status=1; fi
fi
echo "$(( $(date +%s) - start )) s; $([ $status = 0 ] && echo PASSED || echo FAILED)"
exit $status
