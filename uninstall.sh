#!/bin/bash
# Removes the dock. Settings stay in ~/.config/cupertino-dockrc.
prefix=${PREFIX:-$HOME/.local}
"$prefix/bin/cupertino-dock" --quit 2>/dev/null
rm -f "$prefix/bin/cupertino-dock" "$prefix/share/applications/cupertino-dock.desktop" "${XDG_CONFIG_HOME:-$HOME/.config}/autostart/cupertino-dock.desktop"
kbuildsycoca6 >/dev/null 2>&1
echo "Removed. To undo the genie effect: System Settings > Window Management > Desktop Effects."
