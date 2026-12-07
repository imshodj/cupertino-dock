#!/bin/bash
# Runs the dock in an isolated, invisible KWin session and replays a scenario file.
# Usage: tests/nested.sh OUTDIR SCENARIO   (in scenarios, "shot NAME" saves OUTDIR/NAME.png)
set -e
root=$(cd "$(dirname "$0")/.." && pwd); out=$(realpath -m "$1"); scenario=$(realpath "$2")
mkdir -p "$out/bin" "$out/home/config" "$out/run"; chmod 700 "$out/run"
wayland-scanner client-header "$root/tests/fake-input.xml" "$out/bin/fake-input.h"
wayland-scanner private-code "$root/tests/fake-input.xml" "$out/bin/fake-input.c"
cc -I"$out/bin" "$root/tests/drive.c" "$out/bin/fake-input.c" -lwayland-client -lm -o "$out/bin/drive"
cp ~/.config/kdeglobals "$out/home/config/" 2>/dev/null || true
[ -n "$SLOW" ] && XDG_CONFIG_HOME="$out/home/config" kwriteconfig6 --file kdeglobals --group KDE --key AnimationDurationFactor "$SLOW"
[ -f "$out/home/config/plasma-org.kde.plasma.desktop-appletsrc" ] || cp ~/.config/plasma-org.kde.plasma.desktop-appletsrc "$out/home/config/" 2>/dev/null || true
sed -E "s#^shot (.*)#run spectacle -b -n -f -o '$out/\1.png' >/dev/null 2>\&1#" "$scenario" > "$out/scenario"
cat > "$out/session.sh" <<S
#!/bin/bash
sleep 1
qml6 "$root/tests/Wallpaper.qml" >/dev/null 2>&1 &
"$root/cupertino-dock" > "$out/dock.log" 2>&1 &
sleep 3
"$out/bin/drive" < "$out/scenario" > "$out/drive.log" 2>&1
"$root/cupertino-dock" --quit
S
chmod +x "$out/session.sh"
export ROOT="$root"
export XDG_CONFIG_HOME="$out/home/config" KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1
export XDG_CURRENT_DESKTOP=KDE QT_QPA_PLATFORMTHEME=kde QT_QPA_PLATFORM=wayland QT_FORCE_STDERR_LOGGING=1
unset DISPLAY
timeout "${LIMIT:-60}" dbus-run-session kwin_wayland --virtual --width "${W:-1920}" --height "${H:-1080}" --output-count "${OUTPUTS:-1}" --no-lockscreen \
    --no-global-shortcuts --socket "wl-dock-test-$$" --exit-with-session "$out/session.sh" > "$out/kwin.log" 2>&1 || true
grep -vE 'xkbcommon|^$' "$out/dock.log" | head -${LINES_MAX:-40}
