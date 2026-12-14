#!/bin/sh
# NickelMenu invokes /bin/sh. The supervisor owns pausing and restoring Nickel.
set -eu
BASE=/mnt/onboard/.adds/kobochess
cd "$BASE"
umask 077
exec 9>>/tmp/kobochess.lock
flock -n 9 || exit 1
exec >launch.log 2>&1
unset LD_PRELOAD QT_QPA_PLATFORMTHEME QT_STYLE_OVERRIDE QT_SCALE_FACTOR QT_SCREEN_SCALE_FACTORS
ulimit -c 0
case "$(cut -d, -f3 /mnt/onboard/.kobo/version)" in
    4.46.23852) ;;
    *) echo "Firmware differs from build reference 4.46.23852. Runtime device checks still apply." ;;
esac
KOBOCHESS_NICKEL_PID=$(pidof nickel)
[ -n "$KOBOCHESS_NICKEL_PID" ] || { echo "Nickel not running"; exit 1; }
KOBOCHESS_SICKEL_PID=$(pidof sickel || true)
export KOBOCHESS_NICKEL_PID KOBOCHESS_SICKEL_PID
for f in kobochess guard stockfish; do
    [ -x "$f" ] || { echo "Cannot execute $f on this mount"; exit 1; }
done
for f in qt/plugins/platforms/libkobo.so qt/lib/libQt5Widgets.so.5 qt/lib/fonts/DejaVuSans.ttf; do
    [ -s "$f" ] || { echo "Missing $f"; exit 1; }
done
export LD_LIBRARY_PATH="$BASE/qt/lib"
export QT_PLUGIN_PATH="$BASE/qt/plugins"
export QT_QPA_PLATFORM_PLUGIN_PATH="$BASE/qt/plugins/platforms"
export QT_QPA_FONTDIR="$BASE/qt/lib/fonts"
export QT_QPA_PLATFORM="kobo:bpp=32"
# Clara BW: gpio-keys (cover) may already be grabbed by Nickel.
# Verify device names before selecting paths. Keep exclusive touch and power.
if [ "$(cat /sys/class/input/event1/device/name 2>/dev/null)" = "cyttsp5_mt" ] &&
   [ "$(cat /sys/class/input/event2/device/name 2>/dev/null)" = "bd71828-pwrkey" ]; then
    export QT_QPA_PLATFORM="kobo:bpp=32:touchscreen_device=/dev/input/event1:button_devices=/dev/input/event2"
    echo "Using cyttsp5 touch and bd71828 power. Cover events unavailable."
fi
export KOBOCHESS_DATA="$BASE" KOBOCHESS_ENGINE="$BASE/stockfish"
if [ -f diagnostics.enable ] && [ -x display-dump ]; then
    echo "Display diagnostic armed: one read-only capture after 8 seconds"
    (
        exec 9>&-
        sleep 8
        capture_pid=$(pidof kobochess || true)
        if [ -f diagnostics.enable ] &&
           [ "$(readlink "/proc/$capture_pid/exe" 2>/dev/null)" = "$BASE/kobochess" ]; then
            ./display-dump
        fi
    ) &
fi
exec ./guard
