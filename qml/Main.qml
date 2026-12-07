import QtQuick

QtObject {
    id: root
    property DockWindow dock: DockWindow {
        overlay: root.overlay
        ghost: root.ghost
    }
    property Overlay overlay: Overlay {}
    property Ghost ghost: Ghost {}
    property Component settingsComponent: Component { Settings {} }
    property var settings: null
    property Connections links: Connections {
        target: dockModel
        function onSettingsRequested() {
            if (!root.settings) {
                root.settings = root.settingsComponent.createObject(null)
                root.settings.closing.connect(() => { root.settings.destroy(); root.settings = null })
            }
            root.settings.raise()
            root.settings.requestActivate()
        }
    }
}
