import QtQuick

// Full-screen layer holding the context menu or an open stack. Clicking anywhere else closes it.
Window {
    id: overlay
    color: "transparent"
    visible: false
    flags: Qt.FramelessWindowHint
    property bool open: false
    property string mode: "" // menu | stack
    property string key: ""
    property bool hadFocus: false

    function present(m) {
        fade.stop()
        content.opacity = 1
        mode = m
        hadFocus = false
        backend.setupLayer(overlay, "overlay")
        visible = true
        open = true
        requestActivate()
        content.forceActiveFocus()
    }
    function showMenu(k, items, anchor, dock, alt) {
        if (items.length === 0) return
        key = k
        stack.close()
        menu.edge = dock.edge
        menu.anchorPoint = anchor
        menu.items = items
        menu.alt = alt
        present("menu")
        menu.reset()
        Qt.callLater(updateBlur)
    }
    function showStack(path, anchor, dock) {
        stack.edge = dock.edge
        stack.anchorPoint = anchor
        stack.iconSize = dock.tile
        present("stack")
        stack.show(path)
    }
    function close() {
        if (!open) return
        open = false
        if (mode === "stack") stack.hide(); else fade.restart()
    }
    function closed() {
        if (open) return
        visible = false
        menu.items = []
        backend.setBlur(overlay, [])
    }
    function updateBlur() {
        if (!visible) return
        backend.setBlur(overlay, mode === "menu" ? menu.shapes() : stack.shapes())
    }
    onActiveChanged: {
        if (active) { hadFocus = true; menu.alt = backend.altHeld() } // it may have changed before focus arrived
        else if (hadFocus) close()
    }

    Item {
        id: content
        anchors.fill: parent
        focus: true
        Keys.onEscapePressed: overlay.close()
        Keys.onPressed: e => { if (e.key === Qt.Key_Alt) menu.alt = true; else if (overlay.mode === "menu") menu.key(e) }
        Keys.onReleased: e => { if (e.key === Qt.Key_Alt) menu.alt = false }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onPressed: overlay.close()
        }
        MenuPanel {
            id: menu
            visible: overlay.mode === "menu"
            onShapeChanged: Qt.callLater(overlay.updateBlur)
            onTriggered: id => {
                const k = overlay.key
                overlay.close()
                dockModel.menuAction(k, id)
            }
        }
        Stack {
            id: stack
            anchors.fill: parent
            visible: overlay.mode === "stack"
            onShapeChanged: overlay.updateBlur()
            onDismiss: overlay.close()
            onFinished: overlay.closed()
        }
    }
    NumberAnimation { id: fade; target: content; property: "opacity"; to: 0; duration: 90; onFinished: overlay.closed() }
}
