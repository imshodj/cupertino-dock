import QtQuick

// Full-screen, click-through layer that carries a tile while it is dragged.
Window {
    id: ghost
    color: "transparent"
    visible: false
    flags: Qt.FramelessWindowHint | Qt.WindowTransparentForInput
    property bool removing: false
    property var done: null

    function begin(t, size) {
        finish()
        backend.setupLayer(ghost, "ghost")
        image.source = t.iconSource
        icon.width = size
        icon.scale = 1
        icon.opacity = 1
        removing = false
        visible = true
    }
    function moveTo(x, y) { icon.x = x - icon.width / 2; icon.y = y - icon.height / 2 }
    function settle(x, y, callback) {
        done = callback
        toX.to = x - icon.width / 2
        toY.to = y - icon.height / 2
        back.restart()
    }
    function poof() { removing = false; puff.restart() }
    function finish() {
        back.stop()
        puff.stop()
        const f = done
        done = null
        if (f) f()
        visible = false
    }

    Item {
        id: icon
        height: width
        Image { id: image; anchors.fill: parent; sourceSize: Qt.size(256, 256); mipmap: true }
        Rectangle {
            visible: ghost.removing
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.top
            anchors.bottomMargin: 8
            width: text.implicitWidth + 22
            height: 26
            radius: 7
            color: backend.dark ? Qt.rgba(0.16, 0.16, 0.17, 0.92) : Qt.rgba(0.96, 0.96, 0.97, 0.94)
            border.color: Qt.rgba(0.5, 0.5, 0.5, 0.4)
            Text { id: text; anchors.centerIn: parent; text: qsTr("Remove"); font.pixelSize: 13; color: backend.dark ? "#f2f2f2" : "#1d1d1f" }
        }
    }
    ParallelAnimation {
        id: back
        NumberAnimation { id: toX; target: icon; property: "x"; duration: 200; easing.type: Easing.OutCubic }
        NumberAnimation { id: toY; target: icon; property: "y"; duration: 200; easing.type: Easing.OutCubic }
        onFinished: ghost.finish()
    }
    ParallelAnimation {
        id: puff
        NumberAnimation { target: icon; property: "scale"; to: 0.3; duration: 220; easing.type: Easing.InCubic }
        NumberAnimation { target: icon; property: "opacity"; to: 0; duration: 220 }
        onFinished: ghost.finish()
    }
}
