import QtQuick

// macOS-style menu with one level of submenus.
Item {
    id: menu
    property var items: []
    property bool alt: false // Alt is held: show the alternate of each item that has one
    property string edge: "bottom"
    property point anchorPoint
    property int current: -1
    property int subCurrent: -1
    property int openSub: -1
    property string blinking: ""
    readonly property var subItems: openSub >= 0 && items[openSub] ? items[openSub].items : []
    signal triggered(string id)
    signal shapeChanged()
    anchors.fill: parent

    function reset() { current = -1; subCurrent = -1; openSub = -1; blinking = "" }
    function effective(item) { return alt && item?.alternate ? item.alternate : item }
    function choose(item) {
        item = effective(item)
        if (!item || item.separator || item.items || blinking !== "") return
        blinking = item.id // macOS flashes the chosen row once
        blink.restart()
    }
    function shapes() {
        const s = [main.x, main.y, main.width, main.height, main.radius]
        if (sub.visible) s.push(sub.x, sub.y, sub.width, sub.height, sub.radius)
        return s
    }
    function key(e) {
        const inSub = openSub >= 0 && subCurrent >= 0, list = inSub ? subItems : items
        let i = inSub ? subCurrent : current
        if (e.key === Qt.Key_Down || e.key === Qt.Key_Up) {
            const d = e.key === Qt.Key_Down ? 1 : -1
            if (i < 0 && d < 0) i = 0
            for (let n = 0; n < list.length; ++n) { i = (i + d + list.length) % list.length; if (!list[i].separator) break }
            if (inSub) subCurrent = i; else { current = i; openSub = -1 }
        } else if (e.key === Qt.Key_Right) {
            if (!inSub && i >= 0 && items[i].items) { openSub = i; subCurrent = 0 }
        } else if (e.key === Qt.Key_Left) {
            subCurrent = -1; openSub = -1
        } else if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter || e.key === Qt.Key_Space) {
            if (i < 0) return
            if (!inSub && items[i].items) { openSub = i; subCurrent = 0 } else choose(list[i])
        } else return
        e.accepted = true
    }
    Timer { id: blink; interval: 70; onTriggered: { const id = menu.blinking; hold.id = id; menu.blinking = "·"; hold.restart() } }
    Timer { id: hold; property string id; interval: 60; onTriggered: menu.triggered(id) }

    component Panel: Glass {
        id: panel
        property var rows: []
        property bool isSub: false
        property int selected: -1
        signal entered(int row)
        signal picked(int row)
        readonly property bool marks: rows.some(r => r.checked || r.diamond)
        radius: 9
        inset: 26
        shadow: 0.32
        fill: backend.dark ? Qt.rgba(0.13, 0.13, 0.14, 0.62) : Qt.rgba(0.95, 0.95, 0.96, 0.68)
        width: {
            let w = isSub ? 120 : 170
            for (let i = 0; i < list.count; ++i) w = Math.max(w, (list.itemAt(i)?.implicitWidth ?? 0) + 10)
            return Math.ceil(Math.min(360, w))
        }
        height: col.implicitHeight + 10
        MouseArea { anchors.fill: parent } // the panel itself never dismisses
        Column {
            id: col
            x: 5; y: 5
            Repeater {
                id: list
                model: panel.rows
                Item {
                    id: row
                    required property var modelData
                    required property int index
                    readonly property bool sep: !!modelData.separator
                    readonly property bool lit: !sep && panel.selected === index && menu.blinking !== "·"
                    implicitWidth: sep ? 0 : label.implicitWidth + label.x + (modelData.items ? 34 : 14)
                    width: panel.width - 10
                    height: sep ? 11 : 24
                    Rectangle { visible: row.sep; x: 9; y: 5; width: parent.width - 18; height: 1; color: backend.dark ? Qt.rgba(1, 1, 1, 0.16) : Qt.rgba(0, 0, 0, 0.14) }
                    Rectangle { visible: row.lit; anchors.fill: parent; radius: 5; color: backend.dark ? "#0a64d8" : "#2f7cf6" }
                    readonly property color ink: lit ? "white" : backend.dark ? "#f0f0f0" : "#1d1d1f"
                    Text { x: 6; anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 12; color: row.ink; text: row.sep ? "" : row.modelData.checked ? "✓" : row.modelData.diamond ? "◆" : "" }
                    Text {
                        id: label
                        x: panel.marks ? 23 : 10
                        width: Math.min(implicitWidth, row.width - x - (row.modelData.items ? 24 : 8))
                        anchors.verticalCenter: parent.verticalCenter
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                        text: row.sep ? "" : menu.effective(row.modelData).text
                        color: row.ink
                        font.pixelSize: 13
                    }
                    Text { visible: !!row.modelData.items; anchors.right: parent.right; anchors.rightMargin: 9; anchors.verticalCenter: parent.verticalCenter; text: "›"; font.pixelSize: 17; color: row.ink }
                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onEntered: panel.entered(row.sep ? -1 : row.index)
                        onPositionChanged: if (panel.selected !== row.index) panel.entered(row.sep ? -1 : row.index)
                        onClicked: if (!row.sep) panel.picked(row.index)
                    }
                }
            }
        }
        onXChanged: menu.shapeChanged()
        onYChanged: menu.shapeChanged()
        onWidthChanged: menu.shapeChanged()
        onHeightChanged: menu.shapeChanged()
        onVisibleChanged: menu.shapeChanged()
    }

    function clamp(v, max) { return Math.round(Math.max(6, Math.min(max - 6, v))) }

    Panel {
        id: main
        rows: menu.items
        selected: menu.current
        x: menu.clamp(menu.edge === "bottom" ? menu.anchorPoint.x - width / 2 : menu.edge === "left" ? menu.anchorPoint.x : menu.anchorPoint.x - width, menu.width - width)
        y: menu.clamp(menu.edge === "bottom" ? menu.anchorPoint.y - height : menu.anchorPoint.y - height / 2, menu.height - height)
        onEntered: row => { menu.current = row; menu.subCurrent = -1; menu.openSub = row >= 0 && menu.items[row].items ? row : -1 }
        onPicked: row => menu.choose(menu.items[row])
    }
    Panel {
        id: sub
        isSub: true
        visible: menu.openSub >= 0
        rows: menu.subItems
        selected: menu.subCurrent
        readonly property bool flip: main.x + main.width + width > menu.width - 6
        x: Math.round(flip ? main.x - width + 3 : main.x + main.width - 3)
        y: {
            let top = main.y
            for (let i = 0; i < menu.openSub; ++i) top += menu.items[i]?.separator ? 11 : 24
            return menu.clamp(top, menu.height - height)
        }
        onEntered: row => menu.subCurrent = row
        onPicked: row => menu.choose(menu.subItems[row])
    }
}
