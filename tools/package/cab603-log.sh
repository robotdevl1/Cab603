#!/bin/sh
# Starts the game as cab603.sh does and writes how long its pictures take to
# logs/gpu-DATE.txt: the GPU's time, whole and by pass, a line every 5 s, with
# the machine's screen mode and GPU clock. For Steam's Gaming mode too: in
# Desktop mode, Steam > Add a Non-Steam Game > Browse > this file.
# Options go to cab603, as with cab603.sh. The log stays on this machine.
cd "$(dirname "$0")" || exit 1
mkdir -p save roms logs
LOG=logs/gpu-$(date +%Y%m%d-%H%M%S).txt
(
    unset LD_PRELOAD   # Steam's overlay: its complaints would fill the log's head
    echo "started $(date '+%F %T'); options: $*"
    ./cab603 --version 2>/dev/null
    grep '^PRETTY_NAME=' /etc/os-release
    uname -r
    echo "desktop ${XDG_CURRENT_DESKTOP:-?}, session ${XDG_SESSION_TYPE:-?}, gamescope ${GAMESCOPE_WAYLAND_DISPLAY:-no}, HDR layer ${ENABLE_HDR_WSI:-?}/${DXVK_HDR:-?}"
    for m in /sys/class/drm/card*-*/; do   # the screens connected, their first (own) mode
        [ "$(cat "$m/status" 2>/dev/null)" = connected ] && echo "screen $(basename "$m"): $(head -n 1 "$m/modes" 2>/dev/null)"
    done
    # is a window here offered HDR? (vulkaninfo: only where it is installed)
    if command -v vulkaninfo >/dev/null; then
        echo "colour spaces offered:"
        timeout 5 vulkaninfo 2>/dev/null | grep -o 'COLOR_SPACE_[A-Z0-9_]*' | sort | uniq -c
    else echo "no vulkaninfo here"; fi
    echo "settings:"
    grep -E '^(fullscreen|widescreen|smooth|lighting|texture_filter|msaa|render_height|bloom) *=' save/settings.ini 2>/dev/null
    echo
) > "$LOG" 2>&1

# the GPU's clock (MHz) and load beside the game's lines: a GPU half asleep takes longer
clock() {
    while sleep 5 && kill -0 $$ 2>/dev/null; do
        for d in /sys/class/drm/card[0-9]/device; do
            [ -r "$d/gpu_busy_percent" ] || continue
            f=$(cat "$d"/hwmon/hwmon*/freq1_input 2>/dev/null | head -n 1)
            echo "$(date +%T) GPU clock $((${f:-0} / 1000000)) MHz, busy $(cat "$d/gpu_busy_percent") %"
        done
    done
}
clock >> "$LOG" 2>/dev/null &
CLOCK=$!
trap 'kill $CLOCK 2>/dev/null' EXIT
trap 'exit 143' TERM INT HUP
M3_LOG_GPU_TIME=1 ./cab603 "$@" >> "$LOG" 2>&1
CODE=$?
echo "ended $(date '+%F %T'), exit $CODE" >> "$LOG"
exit $CODE
