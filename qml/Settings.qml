import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Window {
    id: win
    title: qsTr("Dock Settings")
    width: 560
    height: body.implicitHeight + 40
    minimumWidth: 480
    visible: true
    readonly property bool dark: backend.dark
    readonly property color ink: dark ? "#f2f2f2" : "#1d1d1f"
    readonly property color accent: "#0a7aff"
    color: dark ? "#1e1e1f" : "#ececec"

    component Card: Rectangle {
        default property alias rows: col.data
        Layout.fillWidth: true
        implicitHeight: col.implicitHeight
        radius: 10
        color: win.dark ? Qt.rgba(1, 1, 1, 0.055) : Qt.rgba(1, 1, 1, 0.75)
        border.color: win.dark ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.07)
        ColumnLayout { id: col; width: parent.width; spacing: 0 }
    }
    component Row_: Item {
        property string label
        property bool last: false
        default property alias control: slot.data
        Layout.fillWidth: true
        implicitHeight: 42
        Text { x: 14; anchors.verticalCenter: parent.verticalCenter; text: label; color: win.ink; font.pixelSize: 13 }
        Item { id: slot; anchors.right: parent.right; anchors.rightMargin: 14; anchors.verticalCenter: parent.verticalCenter; width: childrenRect.width; height: childrenRect.height }
        Rectangle { visible: !last; x: 14; width: parent.width - 28; height: 1; anchors.bottom: parent.bottom; color: win.ink; opacity: 0.08 }
    }
    component Toggle: Switch {
        id: sw
        padding: 0
        indicator: Rectangle {
            implicitWidth: 38; implicitHeight: 22; radius: 11
            color: sw.checked ? win.accent : win.dark ? "#4a4a4c" : "#d0d0d2"
            Behavior on color { ColorAnimation { duration: 140 } }
            Rectangle { x: sw.checked ? 18 : 2; y: 2; width: 18; height: 18; radius: 9; color: "white"; Behavior on x { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } } }
        }
    }
    component Track: Slider {
        id: sl
        width: 230
        padding: 0
        implicitHeight: 22
        background: Rectangle {
            y: sl.height / 2 - 2; width: sl.width; height: 4; radius: 2
            color: win.dark ? "#4a4a4c" : "#d0d0d2"
            Rectangle { width: sl.visualPosition * parent.width; height: 4; radius: 2; color: win.accent; opacity: sl.enabled ? 1 : 0.4 }
        }
        handle: Rectangle { x: sl.visualPosition * (sl.width - 20); y: 1; width: 20; height: 20; radius: 10; color: "white"; border.color: Qt.rgba(0, 0, 0, 0.18) }
    }
    component Choice: Row { // segmented control
        id: seg
        property var options: [] // [value, text]
        property string value
        signal picked(string v)
        spacing: 2
        Repeater {
            model: seg.options
            Rectangle {
                required property var modelData
                readonly property bool on: modelData[0] === seg.value
                width: t.implicitWidth + 22; height: 24; radius: 6
                color: on ? win.accent : win.dark ? Qt.rgba(1, 1, 1, 0.09) : Qt.rgba(0, 0, 0, 0.06)
                Text { id: t; anchors.centerIn: parent; text: modelData[1]; font.pixelSize: 12; color: parent.on ? "white" : win.ink }
                MouseArea { anchors.fill: parent; onClicked: seg.picked(modelData[0]) }
            }
        }
    }

    ColumnLayout {
        id: body
        x: 20; y: 20
        width: parent.width - 40
        spacing: 14
        Card {
            Row_ { label: qsTr("Size"); Track { from: 32; to: 128; value: config.tileSize; onMoved: config.tileSize = value } }
            Row_ { label: qsTr("Magnification"); Toggle { checked: config.magnification; onToggled: config.magnification = checked } }
            Row_ { label: qsTr("Magnified size"); last: true; Track { enabled: config.magnification; from: 40; to: 160; value: config.magnifiedSize; onMoved: config.magnifiedSize = value } }
        }
        Card {
            Row_ { label: qsTr("Position on screen"); Choice { options: [["left", qsTr("Left")], ["bottom", qsTr("Bottom")], ["right", qsTr("Right")]]; value: config.position; onPicked: v => config.position = v } }
            Row_ { label: qsTr("Display"); last: true; Choice { options: [["", qsTr("Primary")]].concat(backend.screens.map(s => [s, s])); value: config.screenName; onPicked: v => config.screenName = v } }
        }
        Card {
            Row_ { label: qsTr("Hide the Dock"); Choice { options: [["never", qsTr("Never")], ["always", qsTr("Automatically")], ["dodge", qsTr("When covered")]]; value: config.hiding; onPicked: v => config.hiding = v } }
            Row_ { label: qsTr("Minimize windows into application icon"); Toggle { checked: config.minimizeToApp; onToggled: config.minimizeToApp = checked } }
            Row_ { label: qsTr("Animate opening applications"); Toggle { checked: config.animateOpening; onToggled: config.animateOpening = checked } }
            Row_ { label: qsTr("Show indicators for open applications"); Toggle { checked: config.showIndicators; onToggled: config.showIndicators = checked } }
            Row_ { label: qsTr("Show recent applications in Dock"); last: true; Toggle { checked: config.showRecents; onToggled: config.showRecents = checked } }
        }
        Card {
            Row_ { label: qsTr("Appearance"); last: true; Choice { options: [["auto", qsTr("Auto")], ["light", qsTr("Light")], ["dark", qsTr("Dark")]]; value: config.appearance; onPicked: v => config.appearance = v } }
        }
    }
}
