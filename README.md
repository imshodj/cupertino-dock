# Cupertino Dock

A GPU-rendered recreation of the macOS Dock for KDE Plasma 6 on Wayland (C++/Qt Quick, layer-shell).

![The dock with an icon magnified under the pointer](preview.png)

Magnification, launch bounce, live thumbnails of minimized windows, unread badges, folder stacks, drag to reorder or
remove, auto-hide, and left, bottom or right placement.

## Requirements
Plasma 6.8 or newer on **Wayland**. Developed and tested only on CachyOS (Arch) with Plasma 6.8, Qt 6.12 and an NVIDIA
GPU; reports from other setups are welcome. On Arch-based systems:

    sudo pacman -S --needed base-devel qt6-base qt6-declarative qt6-shadertools qt6-tools wayland \
        layer-shell-qt plasma-workspace kio kservice kwindowsystem kconfig kcoreaddons

Icons come from your icon theme. The preview uses [WhiteSur](https://github.com/vinceliuice/WhiteSur-icon-theme).

## Install
From a clone of this repository:

    ./install.sh --autostart --genie
    ~/.local/bin/cupertino-dock

Both options are optional: `--autostart` starts the dock at login, and `--genie` switches KWin's minimize animation to
Magic Lamp. If you already have a Plasma panel on the same screen edge, move or remove it.

`cupertino-dock --settings` opens settings, `cupertino-dock --quit` stops it, `./uninstall.sh` removes it.
Settings live in `~/.config/cupertino-dockrc`. The first run imports the apps pinned to your Plasma task manager.

## Using it
- **Click** opens or focuses, **middle-click** opens another instance, **right-click or click-and-hold** shows the menu.
- Hold **Alt** while right-clicking to turn Quit into Force Quit (kills the process; unsaved work is lost).
- **Drag** icons to reorder them, or well out of the Dock to remove them.
- **Drag the separator** to resize; **right-click it** for hiding, magnification, position and settings.
- **Drop files** on an app to open them, on a folder to move them there, on the Trash to delete them.
  Drop a folder or a launcher between icons to add it.

## How it works
- `DockWindow.qml` `step()` runs once per display frame while something moves, and not at all at rest. Springs are
  solved exactly, so motion is the same at 60 and 240 Hz.
- Magnification is a sine displacement field centred on the pointer, so the icon under the cursor stays under it.
- `dockmodel.cpp` merges pinned apps, windows, folders and minimized windows into rows with stable identity.
- `glass.frag` draws the panel; KWin blurs what is behind it.
- The minimize animation belongs to KWin. The dock tells it which slot to aim for.

## Tests
`tests/nested.sh OUTDIR tests/NAME.txt` replays a scenario in an invisible KWin session and saves screenshots.
The session is separate from your desktop, but it runs as you: files it opens, moves or trashes are real.

## License
GPL-3.0-or-later, see [LICENSE](LICENSE).

This is an independent project, not affiliated with or endorsed by Apple. macOS is a trademark of Apple Inc. No Apple
artwork or fonts are included.
