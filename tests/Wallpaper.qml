import QtQuick
import org.kde.layershell as LayerShell
Window {
    visible: true; width: 1920; height: 1080
    LayerShell.Window.layer: LayerShell.Window.LayerBackground
    LayerShell.Window.exclusionZone: -1
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    Rectangle { anchors.fill: parent; gradient: Gradient { GradientStop { position: 0; color: "#1b2a6b" } GradientStop { position: 0.55; color: "#b0487a" } GradientStop { position: 1; color: "#f0a05a" } } }
    Repeater { model: 40; Rectangle { x: index * 50; y: 820 + (index % 3) * 60; width: 26; height: 260; rotation: 20; color: index % 2 ? "#ffffff" : "#20304a"; opacity: 0.55 } }
}
