import QtQuick
import Cupertino

// Folder contents as a fan or a grid, growing out of the Dock tile.
Item {
    id: stack
    property string edge: "bottom"
    property point anchorPoint
    property real iconSize: 56
    property string path: ""
    property real t: 0 // open progress
    property bool fan: false
    readonly property string title: path.split("/").pop()
    signal shapeChanged()
    signal dismiss()
    signal finished()

    function show(p) {
        files.sortBy = config.folderOption(p, "sort", "date")
        files.path = p
        path = p
        const view = config.folderOption(p, "view", "auto")
        // A fan only works upwards from the bottom edge, and only with a handful of files.
        fan = edge === "bottom" && files.count > 0 && (view === "fan" || (view === "auto" && files.count <= fanMax))
        grid.positionViewAtBeginning()
        anim.stop()
        t = 0
        anim.to = 1
        anim.duration = 260
        anim.easing.type = Easing.OutCubic
        anim.restart()
    }
    function hide() { anim.stop(); anim.to = 0; anim.duration = 170; anim.easing.type = Easing.InCubic; anim.restart() }
    function close() { anim.stop(); t = 0; path = ""; files.path = "" }
    function openPath(p) { dismiss(); backend.openFile(p) }
    function shapes() {
        if (fan || t <= 0.02) return []
        const s = 0.15 + 0.85 * t, ox = panel.originX, oy = panel.originY
        return [panel.x + ox - ox * s, panel.y + oy - oy * s, panel.width * s, panel.height * s, panel.radius * s]
    }
    onTChanged: shapeChanged()
    NumberAnimation { id: anim; target: stack; property: "t"; onFinished: if (stack.t === 0) { stack.close(); stack.finished() } }
    FolderModel { id: files }

    component FileIcon: Item {
        property string iconName
        property string preview
        Image { anchors.fill: parent; visible: shot.status !== Image.Ready; source: "image://icon/" + encodeURIComponent(iconName); sourceSize: Qt.size(128, 128); mipmap: true }
        Image { id: shot; anchors.fill: parent; anchors.margins: 3; source: preview; asynchronous: true; autoTransform: true; sourceSize: Qt.size(192, 192); fillMode: Image.PreserveAspectFit; mipmap: true }
    }

    // ---- Fan -----------------------------------------------------------
    readonly property real fanStep: iconSize + 10
    readonly property int fanMax: Math.max(1, Math.min(10, Math.floor((anchorPoint.y - 120) / fanStep) - 1))
    Repeater {
        model: stack.fan ? files : null
        Item {
            id: leaf
            required property int index
            required property string fileName
            required property string filePath
            required property string iconName
            required property string preview
            visible: index < stack.fanMax
            readonly property real n: index + 0.6
            width: stack.iconSize
            height: width
            x: stack.anchorPoint.x - width / 2 + stack.t * (n * n * 1.35)
            y: stack.anchorPoint.y + 10 - stack.t * (n * stack.fanStep + 4)
            z: -index
            rotation: stack.t * n * 1.5
            opacity: Math.min(1, stack.t * 2.5)
            FileIcon { anchors.fill: parent; iconName: leaf.iconName; preview: leaf.preview; opacity: leafMouse.pressed ? 0.6 : 1 }
            FanLabel { text: leaf.fileName; hot: leafMouse.containsMouse }
            MouseArea { id: leafMouse; anchors.fill: parent; anchors.leftMargin: -160; hoverEnabled: true; onClicked: stack.openPath(leaf.filePath) }
        }
    }
    component FanLabel: Rectangle {
        property alias text: caption.text
        property bool hot: false
        anchors.right: parent.left
        anchors.rightMargin: 10
        anchors.verticalCenter: parent.verticalCenter
        width: caption.width + 20
        height: 24
        radius: 12
        opacity: Math.max(0, stack.t * 2 - 1)
        color: hot ? "#0a64d8" : Qt.rgba(0.1, 0.1, 0.11, 0.82)
        Text { id: caption; anchors.centerIn: parent; width: Math.min(implicitWidth, 240); elide: Text.ElideMiddle; textFormat: Text.PlainText; color: "white"; font.pixelSize: 12 }
    }
    Item { // "Open in file manager" at the tip
        visible: stack.fan
        readonly property real n: Math.min(files.count, stack.fanMax) + 0.6
        width: stack.iconSize
        height: width
        x: stack.anchorPoint.x - width / 2 + stack.t * (n * n * 1.35)
        y: stack.anchorPoint.y + 10 - stack.t * (n * stack.fanStep + 4)
        rotation: stack.t * n * 1.5
        opacity: stack.t
        Rectangle {
            anchors.centerIn: parent
            width: parent.width * 0.74; height: width; radius: width / 2
            color: Qt.rgba(0.1, 0.1, 0.11, 0.82)
            border.color: Qt.rgba(1, 1, 1, 0.5)
            Text { anchors.centerIn: parent; text: "↗"; color: "white"; font.pixelSize: parent.width * 0.5 }
        }
        FanLabel {
            hot: tipMouse.containsMouse
            text: files.count > stack.fanMax ? qsTr("%1 more in file manager").arg(files.count - stack.fanMax) : qsTr("Open in file manager")
        }
        MouseArea { id: tipMouse; anchors.fill: parent; anchors.leftMargin: -160; hoverEnabled: true; onClicked: stack.openPath(stack.path) }
    }

    // ---- Grid ----------------------------------------------------------
    Glass {
        id: panel
        visible: !stack.fan
        readonly property int columns: Math.max(3, Math.min(6, Math.ceil(Math.sqrt(files.count * 1.4))))
        readonly property int rowsShown: Math.max(1, Math.min(Math.floor((stack.height * 0.62) / 118), Math.ceil(files.count / columns)))
        radius: 20
        inset: 34
        shadow: 0.36
        fill: backend.dark ? Qt.rgba(0.12, 0.12, 0.13, 0.55) : Qt.rgba(0.95, 0.95, 0.96, 0.58)
        width: columns * 112 + 28
        height: rowsShown * 118 + 88
        x: Math.round(Math.max(8, Math.min(stack.width - width - 8, stack.edge === "bottom" ? stack.anchorPoint.x - width / 2
                      : stack.edge === "left" ? stack.anchorPoint.x : stack.anchorPoint.x - width)))
        y: Math.round(Math.max(8, Math.min(stack.height - height - 8, stack.edge === "bottom" ? stack.anchorPoint.y - height : stack.anchorPoint.y - height / 2)))
        readonly property real originX: stack.edge === "left" ? 0 : stack.edge === "right" ? width : stack.anchorPoint.x - x
        readonly property real originY: stack.edge === "bottom" ? height : stack.anchorPoint.y - y
        opacity: Math.min(1, stack.t * 1.6)
        transform: Scale { origin.x: panel.originX; origin.y: panel.originY; xScale: 0.15 + 0.85 * stack.t; yScale: xScale }
        readonly property color ink: backend.dark ? "#f2f2f2" : "#1d1d1f"

        MouseArea { anchors.fill: parent }
        Text { y: 12; anchors.horizontalCenter: parent.horizontalCenter; text: stack.title; textFormat: Text.PlainText; font.pixelSize: 13; font.weight: Font.DemiBold; color: panel.ink }
        Text { visible: files.count === 0; anchors.centerIn: parent; text: qsTr("This folder is empty"); color: panel.ink; opacity: 0.6; font.pixelSize: 13 }
        GridView {
            id: grid
            x: 14; y: 40
            width: panel.columns * 112
            height: panel.rowsShown * 118
            cellWidth: 112; cellHeight: 118
            clip: true
            model: stack.fan ? null : files
            boundsBehavior: Flickable.DragAndOvershootBounds
            delegate: Item {
                id: cellItem
                required property string fileName
                required property string filePath
                required property string iconName
                required property string preview
                width: 112; height: 118
                Rectangle { anchors.fill: parent; anchors.margins: 3; radius: 10; color: panel.ink; opacity: cellMouse.pressed ? 0.2 : cellMouse.containsMouse ? 0.1 : 0 }
                FileIcon { x: 22; y: 9; width: 68; height: 68; iconName: cellItem.iconName; preview: cellItem.preview }
                Text {
                    x: 7; y: 80; width: 98
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WrapAnywhere
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    text: cellItem.fileName
                    textFormat: Text.PlainText
                    font.pixelSize: 12
                    color: panel.ink
                }
                MouseArea { id: cellMouse; anchors.fill: parent; hoverEnabled: true; onClicked: stack.openPath(cellItem.filePath) }
            }
        }
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 11
            width: openText.implicitWidth + 28; height: 26; radius: 13
            color: Qt.rgba(panel.ink.r, panel.ink.g, panel.ink.b, openMouse.containsMouse ? 0.2 : 0.11)
            Text { id: openText; anchors.centerIn: parent; text: qsTr("Open in file manager"); font.pixelSize: 12; color: panel.ink }
            MouseArea { id: openMouse; anchors.fill: parent; hoverEnabled: true; onClicked: stack.openPath(stack.path) }
        }
    }
}
