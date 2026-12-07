import QtQuick
import QtQuick.Effects

// One tile. DockWindow.step() writes the animated state; everything here only positions itself from it.
Item {
    id: tile
    required property int index
    required property string key
    required property string kind
    required property string name
    required property string iconName
    required property string thumb
    required property bool running
    required property bool launching
    required property bool attention
    required property bool pinned
    required property bool leaving
    required property string badge
    required property real progress

    required property var dock

    // Animated state
    property real grow: dock.ready ? 0 : 1 // linear 0..1; presence is the eased value
    readonly property real presence: grow * grow * (3 - 2 * grow)
    property real shift: 0       // decaying offset after a reorder
    property real base: 0        // resting position along the dock
    property real pos: 0         // magnified start along the dock
    property real len: 0         // magnified length
    property real phase: -1      // bounce phase, <0 = at rest
    property int bouncesLeft: 0
    property bool lifted: false  // being dragged; drawn by Ghost instead

    readonly property bool separator: kind === "separator"
    readonly property real unit: separator ? 0.34 : 1
    readonly property real iconSize: separator ? 0 : len * dock.iconRatio
    readonly property real lift: phase < 0 ? 0 : dock.tile * 0.72 * 4 * phase * (1 - phase)
    readonly property real center: pos + len / 2
    readonly property string iconSource: "image://icon/" + encodeURIComponent(iconName)

    onAttentionChanged: if (attention) { bouncesLeft = 3; dock.kick() }
    onLaunchingChanged: dock.kick()
    onLeavingChanged: dock.kick()

    visible: presence > 0.001

    Item {
        id: icon
        readonly property real edge: tile.dock.margin + tile.dock.pad + tile.lift - tile.dock.slide
        width: tile.iconSize
        height: width
        x: tile.dock.vertical ? (tile.dock.edge === "left" ? edge : tile.dock.width - edge - width) : tile.center - width / 2
        y: tile.dock.vertical ? tile.center - height / 2 : tile.dock.height - edge - height
        visible: !tile.separator && !tile.lifted

        layer.enabled: tile.dock.pressedKey === tile.key || tile.dock.dropKey === tile.key
        layer.effect: MultiEffect { brightness: -0.32 }

        Image {
            anchors.fill: parent
            visible: tile.thumb === ""
            source: tile.separator ? "" : tile.iconSource
            sourceSize: Qt.size(256, 256)
            fillMode: Image.PreserveAspectFit
            mipmap: true
        }
        Image {
            id: shot
            anchors.fill: parent
            anchors.margins: parent.width * 0.04
            visible: tile.thumb !== ""
            source: tile.thumb
            fillMode: Image.PreserveAspectFit
            mipmap: true
        }
        Image { // owning app, bottom right of a minimized window
            visible: tile.thumb !== ""
            width: parent.width * 0.42
            height: width
            x: (parent.width + shot.paintedWidth) / 2 - width * 0.8
            y: (parent.height + shot.paintedHeight) / 2 - height * 0.8
            source: visible ? tile.iconSource : ""
            sourceSize: Qt.size(128, 128)
            mipmap: true
        }
        Rectangle { // unread badge
            visible: tile.badge !== ""
            height: parent.height * 0.36
            width: Math.max(height, count.implicitWidth + height * 0.5)
            radius: height / 2
            color: "#ff3b30"
            x: parent.width - width * 0.82
            y: -height * 0.12
            Text {
                id: count
                anchors.centerIn: parent
                text: tile.badge
                color: "white"
                font.pixelSize: Math.max(1, parent.height * 0.66)
                font.weight: Font.Medium
                renderType: Text.CurveRendering
            }
        }
        Rectangle { // progress
            visible: tile.progress >= 0
            x: parent.width * 0.12
            width: parent.width * 0.76
            height: Math.max(4, parent.height * 0.1)
            y: parent.height * 0.76
            radius: height / 2
            color: Qt.rgba(0, 0, 0, 0.55)
            border.color: Qt.rgba(1, 1, 1, 0.75)
            border.width: 1
            Rectangle {
                x: 1.5; y: 1.5
                height: parent.height - 3
                width: Math.max(height, (parent.width - 3) * tile.progress)
                radius: height / 2
                color: "white"
            }
        }
    }

    Rectangle { // running indicator: fixed size, stays on the bar
        visible: config.showIndicators && tile.running && tile.kind === "app"
        width: Math.max(3, Math.round(tile.dock.tile * 0.07))
        height: width
        radius: width / 2
        opacity: tile.presence
        color: backend.dark ? Qt.rgba(1, 1, 1, 0.85) : Qt.rgba(0, 0, 0, 0.75)
        readonly property real edge: tile.dock.margin + (tile.dock.pad - height) / 2 - tile.dock.slide
        x: tile.dock.vertical ? (tile.dock.edge === "left" ? edge : tile.dock.width - edge - width) : tile.center - width / 2
        y: tile.dock.vertical ? tile.center - height / 2 : tile.dock.height - edge - height
    }

    Rectangle { // separator
        visible: tile.separator
        opacity: tile.presence
        color: backend.dark ? Qt.rgba(1, 1, 1, 0.26) : Qt.rgba(0, 0, 0, 0.22)
        readonly property real across: tile.dock.barThickness * 0.7
        readonly property real edge: tile.dock.margin + (tile.dock.barThickness - across) / 2 - tile.dock.slide
        width: tile.dock.vertical ? across : 1
        height: tile.dock.vertical ? 1 : across
        x: tile.dock.vertical ? (tile.dock.edge === "left" ? edge : tile.dock.width - edge - width) : Math.round(tile.center)
        y: tile.dock.vertical ? Math.round(tile.center) : tile.dock.height - edge - height
    }
}
