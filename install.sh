#!/bin/bash
# Builds and installs for the current user. No root needed.
#   --autostart   start the dock at login
#   --genie       use KWin's Magic Lamp (genie) effect for minimizing
set -e
cd "$(dirname "$0")"
prefix=${PREFIX:-$HOME/.local}
for a in "$@"; do case $a in --autostart) auto=1;; --genie) genie=1;; *) echo "Unknown option: $a"; exit 2;; esac; done
qmake6 cupertino-dock.pro >/dev/null
make shaders/glass.frag.qsb >/dev/null
make -j"$(nproc)" > build.log 2>&1 || { grep -E 'error|Error' build.log; echo "Build failed; see build.log."; exit 1; }
install -Dm755 cupertino-dock "$prefix/bin/cupertino-dock"
# KWin grants window control and thumbnails by matching this file's Exec path, so it must be absolute.
mkdir -p "$prefix/share/applications"
sed "s#@BIN@#$prefix/bin/cupertino-dock#" data/cupertino-dock.desktop.in > "$prefix/share/applications/cupertino-dock.desktop"
kbuildsycoca6 >/dev/null 2>&1 || true
if [ -n "$auto" ]; then
    mkdir -p "${XDG_CONFIG_HOME:-$HOME/.config}/autostart"
    ln -sf "$prefix/share/applications/cupertino-dock.desktop" "${XDG_CONFIG_HOME:-$HOME/.config}/autostart/cupertino-dock.desktop"
fi
if [ -n "$genie" ]; then
    kwriteconfig6 --file kwinrc --group Plugins --key magiclampEnabled true
    kwriteconfig6 --file kwinrc --group Plugins --key squashEnabled false
    qdbus6 org.kde.KWin /Effects unloadEffect squash >/dev/null 2>&1 || true
    qdbus6 org.kde.KWin /Effects loadEffect magiclamp >/dev/null 2>&1 || true
fi
echo "Installed. Start it with: $prefix/bin/cupertino-dock"
